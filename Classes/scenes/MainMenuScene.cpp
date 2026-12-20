// =============================================================================
// 文件：Classes/scenes/MainMenuScene.cpp
// 职责：主菜单场景实现。
// 说明：显示标题与开始/退出按钮，开始冒险时创建新 Run 并切到 MapScene。
// 调用关系：使用 GameSession::startNewRun；通过 Director::replaceScene 切场景。
// =============================================================================

#include "scenes/MainMenuScene.h"

#include "core/BattleTypes.h"
#include "run/GameSession.h"
#include "scenes/CoopScene.h"
#include "scenes/MapScene.h"
#include "ui/SettingsDialog.h"
#include "ui/Theme.h"

USING_NS_CC;

Scene* MainMenuScene::createScene() {
    return MainMenuScene::create();
}

// 主菜单 UI：标题、说明、开始/退出按钮。
bool MainMenuScene::init() {
    if (!Scene::init()) {
        return false;
    }

    sbireui::addBackground(this);

    auto* title = sbireui::makeLabel("slay-the-sbire", 58, sbireui::kAccent);
    title->setPosition(Vec2(sbireui::kWidth / 2.0f, 575.0f));
    addChild(title);

    auto* subtitle =
        sbireui::makeLabel("程序设计范式 · 选题三 · 卡牌构筑冒险", 22, sbireui::kMuted);
    subtitle->setPosition(Vec2(sbireui::kWidth / 2.0f, 515.0f));
    addChild(subtitle);

    auto* description = sbireui::makeWrappedLabel(
        "双角色分支冒险：守灯人保留护盾，灰烬舞者以连击节奏作战。"
        "在回合制战斗中使用卡牌与遗物，战后调整牌组，最终击败本章首领。",
        18, 720.0f, sbireui::kText);
    description->setAlignment(TextHAlignment::CENTER);
    description->setPosition(Vec2(sbireui::kWidth / 2.0f, 444.0f));
    addChild(description);

    auto* startItem =
        sbireui::makeButton("开始冒险 · 守灯人", 26, CC_CALLBACK_1(MainMenuScene::onStart, this));
    auto* dancerItem =
        sbireui::makeButton("开始冒险 · 灰烬舞者", 24,
                            CC_CALLBACK_1(MainMenuScene::onStartDancer, this), sbireui::kBlock);
    auto* coopItem = sbireui::makeButton("双人合作 · 局域网", 26, [this](Ref*) {
        if (!settingsOpen_) Director::getInstance()->replaceScene(CoopScene::create());
    }, sbireui::kHeal);
    auto* settingsItem =
        sbireui::makeButton("游戏设置", 24, CC_CALLBACK_1(MainMenuScene::onSettings, this),
                            sbireui::kText);
    auto* quitItem = sbireui::makeButton("退出游戏", 22, CC_CALLBACK_1(MainMenuScene::onQuit, this),
                                         sbireui::kMuted);

    auto* menu = Menu::create(startItem, dancerItem, coopItem, settingsItem, quitItem, nullptr);
    menu->alignItemsVerticallyWithPadding(16.0f);
    menu->setPosition(Vec2(sbireui::kWidth / 2.0f, 250.0f));
    addChild(menu);

    auto* hint = sbireui::makeLabel("Cocos2d-x 3.17.2 · C++17 · 双角色分支地图版", 14, sbireui::kMuted);
    hint->setPosition(Vec2(sbireui::kWidth / 2.0f, 36.0f));
    addChild(hint);

    return true;
}

// 开始冒险：创建守灯人新局，切到 MapScene。
void MainMenuScene::onStart(Ref* /*sender*/) {
    if (settingsOpen_) {
        return;
    }
    sbire::GameSession::instance().startNewRun(sbire::CharacterId::LanternKeeper);
    Director::getInstance()->replaceScene(MapScene::createScene());
}

// 灰烬舞者：连击型角色，每第 3 张牌追加全体伤害。
void MainMenuScene::onStartDancer(Ref* /*sender*/) {
    if (settingsOpen_) {
        return;
    }
    sbire::GameSession::instance().startNewRun(sbire::CharacterId::AshDancer);
    Director::getInstance()->replaceScene(MapScene::createScene());
}

void MainMenuScene::onSettings(Ref* /*sender*/) {
    if (settingsOpen_) {
        return;
    }
    settingsOpen_ = true;
    auto* dialog = sbireui::SettingsDialog::create([this]() { settingsOpen_ = false; });
    if (dialog != nullptr) {
        addChild(dialog, 100);
    } else {
        settingsOpen_ = false;
    }
}

// 退出：Director::end()。
void MainMenuScene::onQuit(Ref* /*sender*/) {
    if (settingsOpen_) {
        return;
    }
    Director::getInstance()->end();
}
