#include "scenes/BattleScene.h"

#include <unordered_map>

#include "core/BattleEngine.h"
#include "core/Card.h"
#include "core/CardFactory.h"
#include "run/GameSession.h"
#include "scenes/MainMenuScene.h"
#include "scenes/ResultScene.h"
#include "scenes/RewardScene.h"
#include "services/AudioService.h"
#include "ui/BattleBoardView.h"
#include "ui/BattleHUD.h"
#include "ui/BattleLogView.h"
#include "ui/DeckDialog.h"
#include "ui/HandView.h"
#include "ui/QueueView.h"
#include "ui/Theme.h"

USING_NS_CC;

Scene* BattleScene::createScene() {
    return BattleScene::create();
}
//在init之前，enternode已经初始化了战斗的所有场景以及玩家初始化
bool BattleScene::init() {
    if (!Scene::init()) {
        return false;
    }

    session_ = &sbire::GameSession::instance();
    if (session_->phase() != sbire::RunPhase::Battle || !session_->hasBattle()) {
        Director::getInstance()->replaceScene(MainMenuScene::createScene());
        return false;
    }
    engine_ = &session_->battle();//取出战斗引擎

    buildUI();
    bindEvents();// ！！！绑定界面回调，传入场景 this 指针以访问成员变量和方法。这是scene和engine交互的关键环节，所有玩家操作都通过回调传给BattleScene，再由BattleScene调用BattleEngine处理。
    preloadDeckSfx();//预加载所有卡牌的音效，避免出牌时卡顿
    refresh();  // 首次刷新 UI，显示玩家、敌人、手牌和队列状态
    return true;
}

void BattleScene::buildUI() {
    sbireui::addBackground(this);

    board_ = sbireui::BattleBoardView::create(sbireui::kWidth, 432);
    board_->setPosition(0, 220);
    addChild(board_, 5);

    hud_ = sbireui::BattleHUD::create();
    addChild(hud_, 15);
    hand_ = sbireui::HandView::create();
    hud_->addChild(hand_, 1);  // 手牌位于底板之上、提示文字和按钮之下。

    queue_ = sbireui::QueueView::create();
    addChild(queue_, 35);
    logView_ = sbireui::BattleLogView::create();
    addChild(logView_, 50);
}

void BattleScene::bindEvents() {// 绑定界面回调，传入场景 this 指针以访问成员变量和方法。
    hand_->onClick = [this](const sbire::Card* card) { selectCard(card); };
    board_->onEnemyClick = [this](const std::string& id) { playCard(id); };//攻击牌选定地方打出
    hud_->onPlay = [this]() { playCard(); };//其余牌点击打出手牌打出
    hud_->onEndTurn = [this]() { endTurn(); };
    hud_->onBack = [this]() { backToMenu(); };
    hud_->onDeck = [this]() {
        addChild(sbireui::DeckDialog::create(session_->run().deck()), 100);
    };
}

void BattleScene::preloadDeckSfx() {
    // 同名牌多于一张时预开两个播放通道，便于连续出牌。
    std::unordered_map<std::string, int> counts;
    for (const auto& cardId : session_->run().deck()) {
        ++counts[cardId];
    }
    for (const auto& card : engine_->state().deck().hand()) {
        if (card && counts.find(card->id()) == counts.end()) {
            counts[card->id()] = 1;
        }
    }
    for (const auto& pair : counts) {
        if (auto card = sbire::createCard(pair.first)) {
            const int copies = pair.second >= 2 ? 2 : 1;
            sbireui::AudioService::instance().preloadCardSfx(*card, copies);
        }
    }
}

bool BattleScene::canOperate() const {
    return !transitioning_ && !engine_->hasPendingEndTurn() &&
           engine_->state().phase() == sbire::BattlePhase::PlayerTurn;
}

void BattleScene::selectCard(const sbire::Card* card) {
    if (!canOperate()) return;
    if (hand_->selected() == card) {
        hand_->select(nullptr);
        hud_->showHint("已取消选择");
    } else if (engine_->state().energy() < card->cost()) {
        hud_->showHint("能量不足，无法选择这张牌");
        return;
    } else {
        hand_->select(card);
        if (card->target() == sbire::TargetType::Enemy) {
            hud_->showHint("已选中「" + card->name() + "」，点击敌方棋子选择目标");
        } else {
            hud_->showHint("已选中「" + card->name() + "」" + card->description() + "，点击「打出选中」确认");
        }
    }
    refreshSelection();
}

void BattleScene::playCard(const std::string& targetId) {
    if (!canOperate() || !hand_->selected()) return;
    int handIndex = hand_->selectedIndex(engine_->state());
    if (handIndex < 0) return;
    const auto result = engine_->playCard(handIndex, targetId);//这里的playcard只负责校验出牌，成功后立即移出手牌、扣费，并把卡牌放入队尾等待结算。并不会直接结算卡牌效果，结算在processQueue()里调用resolveCard()时执行。返回值result是一个CommandResult结构体，包含是否成功和失败原因。
    if (!result.ok) {
        hud_->showHint("无法出牌：" + result.reason);
        return;
    }

    queue_->enqueue(engine_->playQueue().entries().back(), hand_->takeSelected());
    processQueue();//这一步处理队列既负责动画处理，又负责和engine交互结算卡牌
    hud_->showHint("已加入结算队列（待结算 " + std::to_string(engine_->playQueue().size()) + " 张）");
    refresh();
}

void BattleScene::endTurn() {//这步函数的触发在hud_->onEndTurn回调里，hud_->onEndTurn绑定了hud里的结束回合按钮点击事件，点击按钮时会调用BattleScene::endTurn()
    if (!canOperate()) return;
    hand_->select(nullptr);
    const auto result = engine_->endTurn();//endturn函数负责提交结束请求，其中执行的executeEndTurnNow()会进一步结算回合以及开始敌方回合。返回值result是一个CommandResult结构体，包含是否成功和失败原因。
    if (!result.ok) {
        hud_->showHint("无法结束回合：" + result.reason);
        return;
    }

    if (engine_->hasPendingEndTurn()) {
        hud_->showHint("已排队：待剩余卡牌结算后结束回合");
        refresh();
        return;
    }
    resolveEndTurn();
}

// 入队和飞出完成后尝试推进。已有动画时允许继续入队，但不会重复结算。
void BattleScene::processQueue() {
    if (transitioning_ || queue_->isPlaying()) return;

    const auto* front = engine_->playQueue().peekFront();
    if (front) {
        queue_->playEnter(*front, [this]() { resolveCard(); });// 飞入完成后执行一次牌效，再由飞出完成回调启动下一张牌。
    } else if (engine_->hasPendingEndTurn()) {
        // 最后一张牌已飞出，交给引擎执行之前登记的结束回合。
        if (engine_->resolveNextCard().endTurnExecuted) {
            resolveEndTurn();
            return;
        }
    }
    refreshQueue();
}

// 飞入完成后执行一次牌效，再由飞出完成回调启动下一张牌。
void BattleScene::resolveCard() {
    const auto step = engine_->resolveNextCard();  // 结算队首卡牌，返回本次结算结果
    if (step.resolved && step.card) {
        sbireui::AudioService::instance().playCardSfx(*step.card);
        board_->playPlayerAction(step.card->target(), step.targetId);
        hud_->showHint("已结算「" + step.card->name() + "」");
    }
    if (checkBattleEnd()) return;
    refresh();
    queue_->playExit([this]() { processQueue(); });
}

// 无论立即结束回合还是排队结束回合，到这里引擎都已执行敌方行动。
void BattleScene::resolveEndTurn() {
    board_->playEnemyActions();
    hud_->showHint("敌人行动完毕");
    if (!checkBattleEnd()) refresh();
}

void BattleScene::refresh() {
    const auto& state = engine_->state();
    const auto& encounter = session_->encounter();
    hud_->refresh(state, encounter.name);
    hud_->setEndTurnEnabled(canOperate());
    board_->refresh(sbireui::makeUnitViews(state, encounter.boss));
    refreshSelection();
    refreshQueue();
}

void BattleScene::refreshSelection() {
    hand_->refresh(engine_->state(), canOperate());
    const auto* card = hand_->selected();
    bool ready = canOperate() && card && engine_->state().energy() >= card->cost();
    bool needsTarget = card && card->target() == sbire::TargetType::Enemy;
    board_->setEnemyTargeting(ready && needsTarget);
    hud_->setPlayEnabled(ready && !needsTarget);
}

void BattleScene::refreshQueue() {
    queue_->refresh(engine_->playQueue(), engine_->hasPendingEndTurn());
    logView_->refresh(*engine_, *queue_);
}

bool BattleScene::checkBattleEnd() {
    if (transitioning_) return true;
    if (!engine_->finished() || !session_->settleBattle()) return false;

    transitioning_ = true;
    queue_->clear();
    hand_->select(nullptr);
    refresh();

    const bool lost = session_->phase() == sbire::RunPhase::Defeat;
    hud_->showHint(lost ? "战斗失败……" : "战斗胜利！");
    scheduleOnce([this](float) { leaveBattle(); }, lost ? 1.0f : 0.9f, "leaveBattle");
    return true;
}

void BattleScene::leaveBattle() {
    auto* director = Director::getInstance();
    if (session_->phase() == sbire::RunPhase::Defeat) {
        director->replaceScene(ResultScene::createScene(false));
    } else if (session_->phase() == sbire::RunPhase::Victory) {
        director->replaceScene(ResultScene::createScene(true));
    } else {
        director->replaceScene(RewardScene::createScene());
    }
}

void BattleScene::backToMenu() {
    transitioning_ = true;
    unschedule("leaveBattle");
    queue_->clear();
    Director::getInstance()->replaceScene(MainMenuScene::createScene());
}
