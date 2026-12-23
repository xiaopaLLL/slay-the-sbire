#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace sbire {

class BattleEngine;

constexpr int kMaxPlayers = 2;
using ItemIds = std::vector<std::string>;
enum class RunPhase { Map, Battle, Reward, RelicReward, Rest, Treasure, Victory, Defeat };

// 未填写表示等待本人确认。-1 是已经确认跳过，不能再改选。
struct Picks {
    std::array<std::optional<int>, kMaxPlayers> bySeat{};
    bool complete(int count) const {
        for (int i = 0; i < count; ++i) {
            if (!bySeat[i])
                return false;
        }
        return true;
    }
};

struct MapRoom {
    static constexpr auto phase = RunPhase::Map;
    Picks votes;
};
struct RestRoom {
    static constexpr auto phase = RunPhase::Rest;
    Picks targets;
};
struct CardRoom {
    static constexpr auto phase = RunPhase::Reward;
    Picks picks;
    std::array<ItemIds, kMaxPlayers> offers;
    ItemIds eliteRelics;  // 单机在胜利时就固定，选牌后才可领取
};
struct TreasureRoom {
    static constexpr auto phase = RunPhase::Treasure;
    Picks picks;
    ItemIds pool;
};
struct RelicRoom {
    static constexpr auto phase = RunPhase::RelicReward;
    ItemIds pool;
};
struct BattleRoom {
    static constexpr auto phase = RunPhase::Battle;
    std::unique_ptr<BattleEngine> engine;
};
struct VictoryRoom {
    static constexpr auto phase = RunPhase::Victory;
};
struct DefeatRoom {
    static constexpr auto phase = RunPhase::Defeat;
};

using RoomState = std::variant<MapRoom, BattleRoom, CardRoom, RelicRoom, RestRoom, TreasureRoom,
                               VictoryRoom, DefeatRoom>;

}  // namespace sbire
