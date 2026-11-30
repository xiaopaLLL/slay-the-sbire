#pragma once

#include <cstdint>
#include <string>

#include "core/BattleState.h"
#include "core/Rng.h"

namespace ember {

// 战斗引擎：唯一允许修改 BattleState 的入口。
// UI / 网络层只能调用 playCard / endTurn，然后读取 state() 或订阅事件。
class BattleEngine {
public:
    void start(std::uint32_t seed = 12345);

    CommandResult playCard(int handIndex, const std::string& targetId);
    CommandResult endTurn();

    const BattleState& state() const { return state_; }

private:
    void checkBattleEnd();
    void beginPlayerTurn();

    BattleState state_;
    Rng rng_{12345};
    bool started_ = false;
};

}  // namespace ember
