#pragma once

#include <functional>
#include <string>

#include "cocos2d.h"
#include "coop/CoopTypes.h"

namespace sbire {
class BattleEngine;
class Card;
}

namespace sbireui {
class BattleBoardView;
class BattleHUD;
class HandView;
class QueueView;
class BattleLogView;

// 联机战斗表现适配器：复用单机棋盘、手牌、HUD、日志控件。
// 规则由本客户端自己的 BattleEngine 执行；本类只提交 Action 并刷新结果。
class CoopBattleView : public cocos2d::Node {
public:
    static CoopBattleView* create(sbire::BattleEngine* engine, int seat, int role,
                                  const std::string& encounterName);
    void refresh();
    void setPending(bool pending);
    void setMessage(const std::string& message);

    std::function<void(const sbire::coop::Action&)> onAction;
    std::function<void()> onLeave;
    std::function<bool()> canSubmit;

private:
    bool initWith(sbire::BattleEngine* engine, int seat, int role,
                  const std::string& encounterName);
    bool canOperate() const;
    void selectCard(const sbire::Card* card);
    void playCard(const std::string& targetId = {});
    void endTurn();
    void refreshSelection();
    void refreshQueue();
    void showDeck();

    sbire::BattleEngine* engine_ = nullptr;
    int seat_ = 0;
    int role_ = 0;
    std::string encounterName_;
    std::string message_;
    bool pending_ = false;

    BattleBoardView* board_ = nullptr;
    BattleHUD* hud_ = nullptr;
    HandView* hand_ = nullptr;
    QueueView* queue_ = nullptr;
    BattleLogView* logView_ = nullptr;
};

}  // namespace sbireui
