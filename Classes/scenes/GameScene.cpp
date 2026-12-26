#include "scenes/GameScene.h"

#include <random>

#include "play/LocalGamePort.h"
#include "scenes/MainMenuScene.h"
#include "scenes/RoomPages.h"
#include "services/AudioService.h"
#include "ui/BattlePage.h"
#include "ui/DeckDialog.h"
#include "ui/GameWidgets.h"

USING_NS_CC;
using namespace sbire::play;
using namespace sbireui;
using namespace sbireui::widgets;

GameScene* GameScene::create(std::unique_ptr<IGamePort> port) {
    auto* scene = new GameScene;
    if (!port || !scene->init()) {
        delete scene;
        return nullptr;
    }
    scene->autorelease();
    scene->port_ = std::move(port);
    scene->bgNode_ = Node::create();
    scene->addChild(scene->bgNode_, -100);
    scene->updateBackground("map");
    scene->content_ = Node::create();
    scene->addChild(scene->content_);
    scene->scheduleUpdate();
    return scene;
}

GameScene* GameScene::solo(sbire::CharacterId character) {
    return create(std::make_unique<LocalGamePort>(character, std::random_device{}()));
}

void GameScene::onExit() {
    leaving_ = true;
    unscheduleUpdate();
    Scene::onExit();
    port_.reset();
}

void GameScene::send(const Input& input) {
    if (leaving_ || interrupted_)
        return;
    const auto& view = port_->view();
    // 防止旧页跨阶段提交。动画进度不阻塞同回合的连续操作。
    if (confirmation_ || revision_ != view.revision)
        return;
    const auto before = view.stage;
    const auto result = port_->submit(input);
    if (result != Receipt::Accepted)
        return;
    const auto& after = port_->view();
    if (!after.team() && before == Stage::Reward && after.stage == Stage::Map)
        summary_ = true;
}

// 轮询始终先于演出。规则可以先到达下一页，棋盘留到最后一击播完。
void GameScene::update(float dt) {
    if (leaving_)
        return;
    auto update = port_->poll();
    const auto& v = port_->view();
    const bool changed = revision_ != v.revision || interrupted_ != update.interrupted ||
                         pending_ != update.pending || message_ != update.message;
    pending_ = update.pending;
    message_ = update.message;
    interrupted_ = update.interrupted;
    if (confirmation_ && (interrupted_ || terminal(v.stage))) {
        confirmation_->removeFromParent();
        confirmation_ = nullptr;
    }
    const bool fighting = v.stage == Stage::Loading || v.stage == Stage::Battle;
    if (battle_ && !interrupted_) {
        const bool busy = battle_->present(v, update, dt);
        if (!fighting && busy)
            return;
    }
    if (v.stage != Stage::Reward && !terminal(v.stage))
        report_ = -1;
    revision_ = v.revision;
    if (fighting && battle_ && !interrupted_) {
        if (v.stage == Stage::Loading && !v.me().ready && !pending_)
            send(Loaded{});
    } else if (changed) {
        rebuild();
    }
}

void GameScene::updateBackground(const std::string& bgKey) {
    if (!bgNode_ || bgKey_ == bgKey)
        return;
    bgKey_ = bgKey;
    bgNode_->removeAllChildren();
    const GLubyte scrim = bgKey == "battle" ? 36 : (bgKey == "map" ? 56 : 48);
    addBackground(bgNode_, bgKey, scrim);
}

void GameScene::rebuild() {
    content_->removeAllChildren();
    battle_ = nullptr;
    const auto& v = port_->view();

    if (interrupted_) {
        updateBackground("defeat");
        line(content_, 640, 460, "本局中断", 38, kAccent);
        line(content_, 640, 385, message_, 21, kText, 1060);
        button(content_, 640, 260, 232, "返回主页", [this] { returnToMenu(); });
    } else if (v.stage == Stage::Loading || v.stage == Stage::Battle) {
        updateBackground("battle");
        battle_ = BattlePage::create();
        battle_->submit = [this](const Input& input) { send(input); };
        battle_->leave = [this] { requestLeave(); };
        content_->addChild(battle_);
        battle_->start(v, pending_, message_);
    } else {
        if (v.stage == Stage::Victory) {
            updateBackground("victory");
            AudioService::instance().playSound("audio/sfx/laugh.mp3");
        } else if (v.stage == Stage::Defeat) {
            updateBackground("defeat");
            AudioService::instance().playSound("audio/sfx/lose.wav");
        } else {
            updateBackground("map");
        }
        auto* pages = RoomPages::create();
        pages->submit = [this](const sbire::GameAction& action) { send(action); };
        pages->requestLeave = [this] { requestLeave(); };
        pages->returnToMenu = [this] { returnToMenu(); };
        pages->reportPage = [this](int page) {
            report_ = page;
            revision_ = -1;
        };
        pages->proceed = [this] {
            summary_ = false;
            revision_ = -1;
        };
        pages->restart = [this] {
            if (leaving_)
                return;
            leaving_ = true;
            const auto role = static_cast<sbire::CharacterId>(port_->view().me().role);
            Director::getInstance()->replaceScene(solo(role));
        };
        content_->addChild(pages);
        pages->render(v, pending_, message_, report_, summary_);
    }

    // 同一按钮服务两种模式。弹窗随页面销毁，网络与已确认的战斗表现照常推进。
    if (!interrupted_ && !summary_ && (battle_ || v.stage == Stage::Map)) {
        button(
            content_, battle_ ? 168.0f : 1179.0f, battle_ ? 690.0f : 581.0f,
            battle_ ? 76.0f : 146.0f, "牌组", [this] { showDeck(); }, kBlock, 34, 16);
    }
}

void GameScene::showDeck() {
    if (leaving_ || confirmation_ || content_->getChildByName("deckDialog"))
        return;
    if (battle_)
        battle_->clearHover();
    const auto& deck = port_->view().ownDeck;
    if (!deck.empty()) {
        if (auto* dialog = DeckDialog::create(deck))
            content_->addChild(dialog, 100, "deckDialog");
    }
}

void GameScene::requestLeave() {
    if (leaving_ || confirmation_)
        return;
    if (!port_->view().team() || interrupted_ || terminal(port_->view().stage)) {
        returnToMenu();
        return;
    }
    if (battle_)
        battle_->clearHover();
    confirmation_ = Node::create();
    addChild(confirmation_, 100);
    panel(confirmation_, 640, 360, 1280, 720, Color4B(8, 6, 14, 207));
    auto* swallow = EventListenerTouchOneByOne::create();
    swallow->setSwallowTouches(true);
    swallow->onTouchBegan = [](Touch*, Event*) { return true; };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(swallow, confirmation_);
    panel(confirmation_, 640, 360, 650, 238);
    line(confirmation_, 640, 430, "确认退出本局？", 26, kAccent);
    line(confirmation_, 640, 370, "离开后两人的冒险都会中断，无法继续本局。", 19);
    button(confirmation_, 509, 295, 209, "继续游戏", [this] {
        confirmation_->removeFromParent();
        confirmation_ = nullptr;
    });
    button(confirmation_, 771, 295, 209, "退出本局", [this] { returnToMenu(); }, kDanger);
}

void GameScene::returnToMenu() {
    if (leaving_)
        return;
    leaving_ = true;
    Director::getInstance()->replaceScene(MainMenuScene::createScene());
}
