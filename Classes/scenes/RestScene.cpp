// =============================================================================
// 文件：Classes/scenes/RestScene.cpp
// 职责：营火场景实现。
// 说明：展示恢复量，调用 GameSession::rest 后回到 MapScene。
// 调用关系：使用 GameSession::run/rest；Director::replaceScene 回地图。
// =============================================================================

#include "scenes/RestScene.h"

#include <string>

#include "data/CharacterLibrary.h"
#include "run/GameSession.h"
#include "scenes/MapScene.h"
#include "ui/Theme.h"

USING_NS_CC;

Scene* RestScene::createScene() {
    return RestScene::create();
}

// 营火 UI：显示恢复量和当前 HP。
bool RestScene::init() {
    if (!Scene::init()) {
        return false;
    }

    auto& session = sbire::GameSession::instance();
    const auto& run = session.run();

    sbireui::addBackground(this);
    sbireui::addTitle(this, "营火", 620.0f);

    auto* panel = sbireui::makePanel(760.0f, 320.0f, sbireui::kPanel);
    panel->setPosition(Vec2(sbireui::kWidth / 2.0f, 380.0f));
    addChild(panel);

    auto* flavor = sbireui::makeWrappedLabel(
        "火光在灰烬回廊里摇曳。你可以在这里短暂休息，恢复生命后再继续前进。", 18, 680.0f,
        sbireui::kText);
    flavor->setAlignment(TextHAlignment::CENTER);
    flavor->setPosition(Vec2(sbireui::kWidth / 2.0f, 470.0f));
    addChild(flavor);

    const int heal = session.restHealAmount();
    auto* info =
        sbireui::makeLabel("恢复 " + std::to_string(heal) + " 点生命   当前 HP " +
                               std::to_string(run.hp()) + "/" + std::to_string(run.maxHp()),
                           20, sbireui::kHeal);
    info->setPosition(Vec2(sbireui::kWidth / 2.0f, 400.0f));
    addChild(info);

    auto* hint = sbireui::makeLabel("营火只能使用一次，离开后本节点结束", 14, sbireui::kMuted);
    hint->setPosition(Vec2(sbireui::kWidth / 2.0f, 340.0f));
    addChild(hint);

    auto* menu = Menu::create();
    menu->setPosition(Vec2::ZERO);
    addChild(menu);

    auto* restItem =
        sbireui::makeButton("休息（恢复生命）", 24, CC_CALLBACK_1(RestScene::onRest, this));
    restItem->setPosition(Vec2(500.0f, 240.0f));
    menu->addChild(restItem);

    auto* leaveItem =
        sbireui::makeButton("离开", 22, CC_CALLBACK_1(RestScene::onLeave, this), sbireui::kMuted);
    leaveItem->setPosition(Vec2(780.0f, 240.0f));
    menu->addChild(leaveItem);

    return true;
}

// 休息：GameSession::rest 恢复生命，回 MapScene。
void RestScene::onRest(Ref* /*sender*/) {
    // 同一营火只能成功一次，过期回调不能重复治疗或转场。
    if (sbire::GameSession::instance().rest()) {
        Director::getInstance()->replaceScene(MapScene::createScene());
    }
}

// 不恢复，直接回 MapScene。
void RestScene::onLeave(Ref* /*sender*/) {
    // 主动离开也会结束房间。
    if (sbire::GameSession::instance().leaveRoom()) {
        Director::getInstance()->replaceScene(MapScene::createScene());
    }
}
