#pragma once

#include <string>

#include "core/BattleTypes.h"

namespace sbire {

class BattleState;
struct BattlePlayer;
class Card;

// 遗物基类：不同遗物在固定时机被 BattleEngine 调用。
// 同一时机的多个遗物按“获得顺序”依次触发（见 docs/规则说明.md）。
class Relic {
public:
    virtual ~Relic() = default;

    virtual std::string id() const = 0;             // 遗物 ID，用于遗物查询和整局记录
    virtual std::string name() const = 0;           // 显示名
    virtual std::string description() const = 0;    // 效果说明
    virtual RelicTrigger trigger() const = 0;       // 遗物标记的触发类型

    // 基类回调默认是空实现，参数名写在注释里供阅读，具体遗物按需重写。

    // 开战时调用，在敌人规划初始意图和玩家首次抽牌之前。
    virtual void onBattleStart(BattleState& /*state*/, BattlePlayer& /*owner*/) {}

    // 卡牌效果结算后、该牌进入弃牌堆前调用。
    // card 是打出的牌，targetId 是本次结算传入的目标 ID，可以为空。
    virtual void onCardPlayed(BattleState& /*state*/, BattlePlayer& /*owner*/, const Card& /*card*/,
                              const std::string& /*targetId*/) {}

    // 玩家结束回合时调用，在弃置手牌之后、结算玩家中毒之前。
    virtual void onTurnEnd(BattleState& /*state*/, BattlePlayer& /*owner*/) {}
};

}  // namespace sbire
