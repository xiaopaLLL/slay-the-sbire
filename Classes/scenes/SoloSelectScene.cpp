#include "scenes/SoloSelectScene.h"

#include <string>

#include "core/BattleTypes.h"
#include "data/CharacterLibrary.h"
#include "data/RelicLibrary.h"
#include "scenes/GameScene.h"
#include "scenes/MainMenuScene.h"
#include "services/AudioService.h"
#include "ui/DeckDialog.h"
#include "ui/GameWidgets.h"

USING_NS_CC;
using namespace sbireui;
using namespace sbireui::widgets;

bool SoloSelectScene::init() {
    if (!Scene::init())
        return false;
    addBackground(this, "select", 68);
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
    AudioService::instance().playSound(
        role == static_cast<int>(sbire::CharacterId::AshDancer) ? "audio/sfx/kakatte.mp3"
                                                                : "audio/sfx/laugh_short.wav");
    dirty_ = true;
}

void SoloSelectScene::rebuild() {
    dirty_ = false;
    content_->removeAllChildren();

    button(content_, 100, 673, 140, "返回", [this] { returnToMenu(); }, kMuted, 38, 18);
    addTitle(content_, "选择角色", 648);

    RoleCardSpec spec;
    spec.header = "出战角色";
    spec.status = selectedRole_ >= 0 ? "已选" : "未选";
    spec.role = selectedRole_;
    spec.highlight = true;
    spec.ready = selectedRole_ >= 0;
    roleCard(content_, 640.0f, 434.0f, spec);

    rolePicker(content_, 256.0f, selectedRole_, deckOpen_, [this](int role) { selectRole(role); });

    const bool ready = selectedRole_ >= 0 && !deckOpen_;
    button(content_, 499, 180, 255, "查看牌组", ready ? Click([this] { showDeck(); }) : Click{},
           kBlock);
    button(content_, 781, 180, 255, "开始游戏", ready ? Click([this] { startRun(); }) : Click{},
           kAccent);

    if (selectedRole_ >= 0) {
        const auto& role = sbire::characterDef(static_cast<sbire::CharacterId>(selectedRole_));
        const std::string detail = "初始牌组 " + std::to_string(role.startingDeck.size()) +
                                   " 张   ·   " + sbire::relicName(role.startingRelic) + "：" +
                                   sbire::relicDescription(role.startingRelic);
        panel(content_, 640, 102, 820, 44, Color4B(20, 15, 34, 195));
        line(content_, 640, 102, detail, 17, kText, 790);
    }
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
    AudioService::instance().playSound(
        selectedRole_ == static_cast<int>(sbire::CharacterId::AshDancer)
            ? "audio/sfx/andy.mp3"
            : "audio/sfx/laugh_short.wav");
    const auto id = static_cast<sbire::CharacterId>(selectedRole_);
    Director::getInstance()->replaceScene(GameScene::solo(id));
}

void SoloSelectScene::returnToMenu() {
    if (leaving_ || deckOpen_)
        return;
    leaving_ = true;
    Director::getInstance()->replaceScene(MainMenuScene::createScene());
}
