#include "ui/BattleHUD.h"

#include "core/BattleState.h"
#include "core/Relic.h"
#include "ui/Bar.h"
#include "ui/Theme.h"

namespace sbireui {
using namespace cocos2d;

bool BattleHUD::init() {
    if (!Node::init()) return false;
    buildTopBar();
    buildBottomBar();
    return true;
}

void BattleHUD::buildTopBar() {
    // 以下坐标均相对顶部栏左下角。
    auto* top = LayerColor::create(Color4B(24, 20, 34, 246), kWidth, 64);
    top->setPosition(0, kHeight - 64);
    addChild(top);
    top->addChild(LayerColor::create(Color4B(82, 72, 102, 230), kWidth, 2));

    auto* back = makeButton("← 主菜单", 16, [this](Ref*) {
        if (onBack) onBack();
    }, kMuted);
    auto* deck = makeButton("牌组", 16, [this](Ref*) {
        if (onDeck) onDeck();
    }, kBlock);
    deck->setPosition(880.0f, 0.0f);
    auto* menu = Menu::create(back, deck, nullptr);
    menu->setPosition(58, 32);
    top->addChild(menu);

    for (float x : {114.0f, 416.0f}) {
        auto* divider = LayerColor::create(Color4B(68, 58, 86, 200), 1, 38);
        divider->setPosition(x, 13);
        top->addChild(divider);
    }

    titleLabel_ = makeLabel("", 17, kAccent);
    titleLabel_->setAnchorPoint({0, 0.5f});
    titleLabel_->setPosition(128, 32);
    top->addChild(titleLabel_);

    playerNameLabel_ = makeLabel("", 16);
    playerNameLabel_->setAnchorPoint({0, 0.5f});
    playerNameLabel_->setPosition(432, 44);
    top->addChild(playerNameLabel_);

    playerHpBar_ = Bar::create(168, 15, kHeal);
    playerHpBar_->setPosition(616, 44);
    top->addChild(playerHpBar_);
    playerHpLabel_ = makeLabel("", 12);
    playerHpLabel_->setPosition(616, 44);
    top->addChild(playerHpLabel_);

    playerStatusLabel_ = makeLabel("", 14, kMuted);
    playerStatusLabel_->setAnchorPoint({0, 0.5f});
    playerStatusLabel_->setPosition(716, 44);
    top->addChild(playerStatusLabel_);

    relicLabel_ = makeLabel("", 13, kBlock);
    relicLabel_->setAnchorPoint({0, 0.5f});
    relicLabel_->setPosition(432, 18);
    top->addChild(relicLabel_);
}

void BattleHUD::buildBottomBar() {
    auto* dock = LayerColor::create(Color4B(24, 20, 32, 236), kWidth, 216);
    addChild(dock);
    auto* line = LayerColor::create(Color4B(76, 66, 94, 220), kWidth, 2);
    line->setPosition(0, 216);
    addChild(line);

    energyLabel_ = makeLabel("", 18, kAccent);
    energyLabel_->setAnchorPoint(Vec2::ZERO);
    energyLabel_->setPosition(28, 24);
    addChild(energyLabel_, 2);

    pileLabel_ = makeLabel("", 14, kMuted);
    pileLabel_->setAnchorPoint(Vec2::ZERO);
    pileLabel_->setPosition(146, 27);
    addChild(pileLabel_, 2);

    hintLabel_ = makeLabel("点击手牌选中，再点敌人棋子或「打出选中」加入结算队列", 14, kMuted);
    hintLabel_->setPosition(kWidth / 2, 202);
    addChild(hintLabel_, 2);

    playSelectedItem_ = makeButton("打出选中", 21, [this](Ref*) {
        if (onPlay) onPlay();
    }, kMuted);
    playSelectedItem_->setPosition(1042, 34);
    endTurnItem_ = makeButton("结束回合", 23, [this](Ref*) {
        if (onEndTurn) onEndTurn();
    });
    endTurnItem_->setPosition(1178, 34);
    auto* menu = Menu::create(playSelectedItem_, endTurnItem_, nullptr);
    menu->setPosition(Vec2::ZERO);
    addChild(menu, 3);
}

void BattleHUD::refresh(const sbire::BattleState& state, const std::string& encounterName) {
    refreshForSeat(state, 0, encounterName);
}

void BattleHUD::refreshForSeat(const sbire::BattleState& state, int seat,
                               const std::string& encounterName) {
    titleLabel_->setString(encounterName + " · 第 " + std::to_string(state.turn()) + " 回合");
    const auto& player = state.participant(seat);
    playerNameLabel_->setString(player.name);
    playerHpLabel_->setString("HP " + std::to_string(player.actor.hp()) + "/" +
                              std::to_string(player.actor.maxHp()));
    playerHpBar_->setRatio(player.actor.maxHp() > 0
                               ? float(player.actor.hp()) / player.actor.maxHp()
                               : 0);

    int block = player.actor.block();
    int poison = player.actor.status(sbire::StatusType::Poison);
    playerStatusLabel_->setString("护盾 " + std::to_string(block) + "   中毒 " +
                                  std::to_string(poison));
    playerStatusLabel_->setTextColor(poison > 0 ? kPoison : (block > 0 ? kBlock : kMuted));

    std::string names;
    for (const auto& relic : player.relics) {
        if (!names.empty()) names += "、";
        names += relic ? relic->name() : "?";
    }
    relicLabel_->setString(names.empty() ? "遗物：无" : "遗物：" + names);
    energyLabel_->setString("能量 " + std::to_string(player.energy) + "/" +
                            std::to_string(sbire::kEnergyPerTurn));
    pileLabel_->setString("抽牌堆 " + std::to_string(player.deck.drawPileSize()) +
                          "   弃牌堆 " + std::to_string(player.deck.discardPileSize()));
}

void BattleHUD::showHint(const std::string& text) {
    hintLabel_->setString(text);
}

void BattleHUD::setPlayEnabled(bool enabled) {
    playSelectedItem_->setEnabled(enabled);
}

void BattleHUD::setEndTurnEnabled(bool enabled) {
    endTurnItem_->setEnabled(enabled);
}
}  // namespace sbireui
