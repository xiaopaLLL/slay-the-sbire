#include "scenes/MainMenuScene.h"

#include "core/BattleTypes.h"
#include "run/GameSession.h"
#include "scenes/MapScene.h"
#include "ui/Theme.h"

USING_NS_CC;

Scene* MainMenuScene::createScene() { return MainMenuScene::create(); }

bool MainMenuScene::init() {
    if (!Scene::init()) {
        return false;
    }

    emberui::addBackground(this);

    auto* title = emberui::makeLabel("slay-the-sbire", 58, emberui::kAccent);
    title->setPosition(Vec2(emberui::kWidth / 2.0f, 500.0f));
    addChild(title);

    auto* subtitle = emberui::makeLabel("程序设计范式 · 选题三 · 卡牌构筑冒险", 22,
                                        emberui::kMuted);
    subtitle->setPosition(Vec2(emberui::kWidth / 2.0f, 448.0f));
    addChild(subtitle);

    auto* description = emberui::makeWrappedLabel(
        "单角色、单层直线冒险：使用守灯人依次挑战敌人，在回合制战斗中使用卡牌与遗物，"
        "战后调整牌组，最终击败首领「余烬骑士」。",
        18, 720.0f, emberui::kText);
    description->setAlignment(TextHAlignment::CENTER);
    description->setPosition(Vec2(emberui::kWidth / 2.0f, 370.0f));
    addChild(description);

    auto* startItem = emberui::makeButton("开始冒险", 30,
                                          CC_CALLBACK_1(MainMenuScene::onStart, this));
    auto* quitItem = emberui::makeButton("退出游戏", 26,
                                         CC_CALLBACK_1(MainMenuScene::onQuit, this),
                                         emberui::kMuted);

    auto* menu = Menu::create(startItem, quitItem, nullptr);
    menu->alignItemsVerticallyWithPadding(28.0f);
    menu->setPosition(Vec2(emberui::kWidth / 2.0f, 260.0f));
    addChild(menu);

    auto* hint = emberui::makeLabel("Cocos2d-x 3.17.2 · C++17 · 单层直线版", 14,
                                    emberui::kMuted);
    hint->setPosition(Vec2(emberui::kWidth / 2.0f, 36.0f));
    addChild(hint);

    return true;
}

void MainMenuScene::onStart(Ref* /*sender*/) {
    ember::GameSession::instance().startNewRun(ember::CharacterId::LanternKeeper);
    Director::getInstance()->replaceScene(MapScene::createScene());
}

void MainMenuScene::onQuit(Ref* /*sender*/) { Director::getInstance()->end(); }
