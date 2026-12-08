#pragma once

#include <string>

#include "core/BattleTypes.h"

namespace ember {

class BattleState;
class Card;

// 遗物基类：不同遗物在固定时机被 BattleEngine 调用。
// 同一时机的多个遗物按“获得顺序”依次触发（见 docs/规则说明.md）。
class Relic {
public:
    virtual ~Relic() = default;

    virtual std::string id() const = 0;
    virtual std::string name() const = 0;
    virtual std::string description() const = 0;
    virtual RelicTrigger trigger() const = 0;

    virtual void onBattleStart(BattleState& /*state*/) {}
    virtual void onCardPlayed(BattleState& /*state*/,
                              const Card& /*card*/,
                              const std::string& /*targetId*/) {}
    virtual void onTurnEnd(BattleState& /*state*/) {}
};

}  // namespace ember
