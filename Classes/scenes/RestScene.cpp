#include "scenes/RestScene.h"

#include <string>

#include "data/CharacterLibrary.h"
#include "run/GameSession.h"
#include "scenes/MapScene.h"
#include "ui/Theme.h"

USING_NS_CC;

Scene* RestScene::createScene() { return RestScene::create(); }

bool RestScene::init() {
    if (!Scene::init()) {
        return false;
    }

    auto& session = ember::GameSession::instance();
    const auto& run = session.run();

    emberui::addBackground(this);
    emberui::addTitle(this, "营火", 620.0f);

    auto* panel = emberui::makePanel(760.0f, 320.0f, emberui::kPanel);
    panel->setPosition(Vec2(emberui::kWidth / 2.0f, 380.0f));
    addChild(panel);

    auto* flavor = emberui::makeWrappedLabel(
        "火光在灰烬回廊里摇曳。你可以在这里短暂休息，恢复生命后再继续前进。", 18, 680.0f,
        emberui::kText);
    flavor->setAlignment(TextHAlignment::CENTER);
    flavor->setPosition(Vec2(emberui::kWidth / 2.0f, 470.0f));
    addChild(flavor);

    const int heal = session.restHealAmount();
    auto* info = emberui::makeLabel(
        "恢复 " + std::to_string(heal) + " 点生命   当前 HP " + std::to_string(run.hp()) +
            "/" + std::to_string(run.maxHp()),
        20, emberui::kHeal);
    info->setPosition(Vec2(emberui::kWidth / 2.0f, 400.0f));
    addChild(info);

    auto* hint = emberui::makeLabel("营火只能使用一次，离开后本节点结束", 14, emberui::kMuted);
    hint->setPosition(Vec2(emberui::kWidth / 2.0f, 340.0f));
    addChild(hint);

    auto* menu = Menu::create();
    menu->setPosition(Vec2::ZERO);
    addChild(menu);

    auto* restItem = emberui::makeButton("休息（恢复生命）", 24,
                                         CC_CALLBACK_1(RestScene::onRest, this));
    restItem->setPosition(Vec2(500.0f, 240.0f));
    menu->addChild(restItem);

    auto* leaveItem = emberui::makeButton("离开", 22, CC_CALLBACK_1(RestScene::onLeave, this),
                                          emberui::kMuted);
    leaveItem->setPosition(Vec2(780.0f, 240.0f));
    menu->addChild(leaveItem);

    return true;
}

void RestScene::onRest(Ref* /*sender*/) {
    ember::GameSession::instance().rest();
    Director::getInstance()->replaceScene(MapScene::createScene());
}

void RestScene::onLeave(Ref* /*sender*/) {
    Director::getInstance()->replaceScene(MapScene::createScene());
}
