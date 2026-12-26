#include "scenes/SoloSelectScene.h"

#include <string>

#include "core/BattleTypes.h"
#include "data/CharacterLibrary.h"
#include "data/RelicLibrary.h"
#include "scenes/GameScene.h"
#include "scenes/MainMenuScene.h"
#include "ui/DeckDialog.h"
#include "ui/GameWidgets.h"

USING_NS_CC;
using namespace sbireui;
using namespace sbireui::widgets;

bool SoloSelectScene::init() {
    if (!Scene::init())
        return false;
    addBackground(this);
    content_ = Node::create();
    addChild(content_);

    const auto& characters = sbire::allCharacters();
    if (!characters.empty())
        selectedRole_ = static_cast<int>(characters.front().id);

    rebuild();
    scheduleUpdate();
    return true;
}

void SoloSelectScene::onExit() {
    unscheduleUpdate();
    Scene::onExit();
}

void SoloSelectScene::update(float) {
    if (leaving_ || !dirty_)
        return;
    rebuild();
}

void SoloSelectScene::selectRole(int role) {
    if (leaving_ || deckOpen_ || selectedRole_ == role)
        return;
    selectedRole_ = role;
    dirty_ = true;  // 下一帧再重建按钮，避免在点击回调中销毁当前 Menu。
}

void SoloSelectScene::rebuild() {
    dirty_ = false;
    content_->removeAllChildren();

    button(content_, 100, 673, 150, "返回主菜单", [this] { returnToMenu(); }, kMuted, 38, 17);
    addTitle(content_, "单人冒险 · 选择角色", 660);
    line(content_, 640, 604, "选择一名角色开始探索灰烬回廊", 20, kBlock, 1140);
    line(content_, 640, 569, "各角色拥有独立的生命、专属机制、初始遗物与奖励牌池。", 17, kMuted);

    RoleCardSpec spec;
    spec.header = "单人冒险  ·  出战角色";
    spec.status = selectedRole_ >= 0 ? "已选定" : "未选角";
    spec.role = selectedRole_;
    spec.highlight = true;
    spec.ready = selectedRole_ >= 0;
    roleCard(content_, 640.0f, 408.0f, spec);

    rolePicker(content_, 235.0f, selectedRole_, deckOpen_, [this](int role) { selectRole(role); });

    const bool ready = selectedRole_ >= 0 && !deckOpen_;
    button(content_, 499, 166, 255, "查看初始牌组", ready ? Click([this] { showDeck(); }) : Click{},
           kBlock);
    button(content_, 781, 166, 255, "开始冒险", ready ? Click([this] { startRun(); }) : Click{},
           kAccent);

    if (selectedRole_ >= 0) {
        const auto& role = sbire::characterDef(static_cast<sbire::CharacterId>(selectedRole_));
        const std::string detail = "初始牌组 " + std::to_string(role.startingDeck.size()) +
                                   " 张   ·   " + sbire::relicName(role.startingRelic) + "：" +
                                   sbire::relicDescription(role.startingRelic);
        line(content_, 640, 103, detail, 17, kText, 1120);
    }
    line(content_, 640, 53, "在回合制战斗中使用卡牌与遗物，战后调整牌组，最终击败本章首领。", 17,
         kMuted);
}

void SoloSelectScene::showDeck() {
    if (leaving_ || deckOpen_ || selectedRole_ < 0)
        return;
    const auto& deck =
        sbire::characterDef(static_cast<sbire::CharacterId>(selectedRole_)).startingDeck;
    if (deck.empty())
        return;
    deckOpen_ = true;
    auto* dialog = DeckDialog::create(deck, [this]() { deckOpen_ = false; });
    if (dialog != nullptr) {
        addChild(dialog, 100);
    } else {
        deckOpen_ = false;
    }
}

void SoloSelectScene::startRun() {
    if (leaving_ || deckOpen_ || selectedRole_ < 0)
        return;
    leaving_ = true;
    const auto id = static_cast<sbire::CharacterId>(selectedRole_);
    Director::getInstance()->replaceScene(GameScene::solo(id));
}

void SoloSelectScene::returnToMenu() {
    if (leaving_ || deckOpen_)
        return;
    leaving_ = true;
    Director::getInstance()->replaceScene(MainMenuScene::createScene());
}
