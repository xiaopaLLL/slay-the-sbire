#pragma once

#include <functional>
#include "cocos2d.h"

namespace sbire { class BattleState; }

namespace sbireui {
class Bar;

// 顶部战况和底部操作栏。按钮只通知场景，出牌规则由战斗引擎处理。
class BattleHUD : public cocos2d::Node {
public:
    CREATE_FUNC(BattleHUD);
    bool init() override;
    void refresh(const sbire::BattleState& state, const std::string& encounterName);
    void refreshForSeat(const sbire::BattleState& state, int seat,
                        const std::string& encounterName);
    void showHint(const std::string& text);
    void setPlayEnabled(bool enabled);
    void setEndTurnEnabled(bool enabled);

    std::function<void()> onPlay;
    std::function<void()> onEndTurn;
    std::function<void()> onBack;
    std::function<void()> onDeck;

private:
    void buildTopBar();
    void buildBottomBar();

    cocos2d::Label* titleLabel_ = nullptr;
    cocos2d::Label* playerNameLabel_ = nullptr;
    cocos2d::Label* playerHpLabel_ = nullptr;
    cocos2d::Label* playerStatusLabel_ = nullptr;
    cocos2d::Label* relicLabel_ = nullptr;
    Bar* playerHpBar_ = nullptr;

    cocos2d::Label* energyLabel_ = nullptr;
    cocos2d::Label* pileLabel_ = nullptr;
    cocos2d::Label* hintLabel_ = nullptr;
    cocos2d::MenuItemLabel* playSelectedItem_ = nullptr;
    cocos2d::MenuItemLabel* endTurnItem_ = nullptr;
};
}  // namespace sbireui
