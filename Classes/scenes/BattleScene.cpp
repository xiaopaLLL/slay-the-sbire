#include "scenes/BattleScene.h"

#include <string>

#include "core/Card.h"
#include "scenes/MainMenuScene.h"

USING_NS_CC;

Scene* BattleScene::createScene() {
    return BattleScene::create();
}

bool BattleScene::init() {
    if (!Scene::init()) {
        return false;
    }

    engine_.start(42);

    const auto visibleSize = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();

    auto title = Label::createWithSystemFont("战斗 · 灰烬回廊", "Microsoft YaHei", 36);
    title->setPosition(Vec2(origin.x + visibleSize.width / 2,
                            origin.y + visibleSize.height * 0.88f));
    addChild(title);

    enemyLabel_ = Label::createWithSystemFont("", "Microsoft YaHei", 24);
    enemyLabel_->setPosition(Vec2(origin.x + visibleSize.width / 2,
                                  origin.y + visibleSize.height * 0.72f));
    addChild(enemyLabel_);

    playerLabel_ = Label::createWithSystemFont("", "Microsoft YaHei", 22);
    playerLabel_->setPosition(Vec2(origin.x + visibleSize.width / 2,
                                   origin.y + visibleSize.height * 0.56f));
    addChild(playerLabel_);

    handLabel_ = Label::createWithSystemFont("", "Microsoft YaHei", 18);
    handLabel_->setPosition(Vec2(origin.x + visibleSize.width / 2,
                                 origin.y + visibleSize.height * 0.42f));
    addChild(handLabel_);

    statusLabel_ = Label::createWithSystemFont("", "Microsoft YaHei", 16);
    statusLabel_->setPosition(Vec2(origin.x + visibleSize.width / 2,
                                   origin.y + visibleSize.height * 0.30f));
    statusLabel_->setTextColor(Color4B(200, 200, 200, 255));
    addChild(statusLabel_);

    auto playItem = MenuItemLabel::create(
        Label::createWithSystemFont("打出第一张牌", "Microsoft YaHei", 24),
        CC_CALLBACK_1(BattleScene::onPlayFirst, this));
    auto endItem = MenuItemLabel::create(
        Label::createWithSystemFont("结束回合", "Microsoft YaHei", 24),
        CC_CALLBACK_1(BattleScene::onEndTurn, this));
    auto backItem = MenuItemLabel::create(
        Label::createWithSystemFont("返回菜单", "Microsoft YaHei", 24),
        CC_CALLBACK_1(BattleScene::onBack, this));

    auto menu = Menu::create(playItem, endItem, backItem, nullptr);
    menu->alignItemsHorizontallyWithPadding(30.0f);
    menu->setPosition(Vec2(origin.x + visibleSize.width / 2, origin.y + 60.0f));
    addChild(menu);

    refresh();
    return true;
}

void BattleScene::refresh() {
    const auto& state = engine_.state();

    enemyLabel_->setString("灰烬狼   HP " + std::to_string(state.enemy().hp()) + "/" +
                           std::to_string(state.enemy().maxHp()) + "   中毒 " +
                           std::to_string(state.enemy().status(ember::StatusType::Poison)));

    playerLabel_->setString("守灯人   HP " + std::to_string(state.player().hp()) + "/" +
                            std::to_string(state.player().maxHp()) + "   护盾 " +
                            std::to_string(state.player().block()) + "   能量 " +
                            std::to_string(state.energy()));

    std::string handText = "手牌：";
    for (const auto& card : state.deck().hand()) {
        if (card) {
            handText += card->name() + "(" + std::to_string(card->cost()) + ")  ";
        }
    }
    if (state.deck().hand().empty()) {
        handText += "（空）";
    }
    handLabel_->setString(handText);

    if (!state.log().empty()) {
        statusLabel_->setString(state.log().back());
    }

    switch (state.phase()) {
        case ember::BattlePhase::Victory:
            statusLabel_->setString("战斗胜利！点击“返回菜单”重新开始。");
            break;
        case ember::BattlePhase::Defeat:
            statusLabel_->setString("战斗失败……点击“返回菜单”重新开始。");
            break;
        default:
            break;
    }
}

void BattleScene::onPlayFirst(Ref* /*sender*/) {
    if (engine_.state().deck().hand().empty()) {
        statusLabel_->setString("没有手牌，请结束回合。");
        return;
    }
    const auto result = engine_.playCard(0, "enemy");
    if (!result.ok) {
        statusLabel_->setString("无法出牌：" + result.reason);
        return;
    }
    refresh();
}

void BattleScene::onEndTurn(Ref* /*sender*/) {
    const auto result = engine_.endTurn();
    if (!result.ok) {
        statusLabel_->setString("无法结束回合：" + result.reason);
        return;
    }
    refresh();
}

void BattleScene::onBack(Ref* /*sender*/) {
    Director::getInstance()->replaceScene(MainMenuScene::createScene());
}
