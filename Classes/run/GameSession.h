#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/Rng.h"
#include "run/Encounter.h"
#include "run/RunMap.h"
#include "run/RunState.h"

namespace sbire {

class BattleEngine;

// 图形界面跨场景共享的“本局状态”：RunState + 地图 + 当前战斗。
// 控制台版不依赖它，直接用 ActRunner 驱动同一套 run/core 规则。
class GameSession {
public:
    static GameSession& instance();

    GameSession(const GameSession&) = delete;
    GameSession& operator=(const GameSession&) = delete;
    ~GameSession();

    void startNewRun(CharacterId character, std::uint32_t seed = 0);

    RunState& run() {
        return run_;
    }
    const RunState& run() const {
        return run_;
    }
    const RunMap& map() const {
        return map_;
    }
    Rng& rng() {
        return rng_;
    }

    bool enterNode(int nodeId);
    NodeType currentNodeType() const;
    const Encounter& encounter() const {
        return encounter_;
    }

    BattleEngine& battle() {
        return *battle_;
    }
    bool hasBattle() const {
        return battle_ != nullptr;
    }
    // 仅首次结算已分胜负的本场战斗时返回 true。场景据此安排转场。
    bool settleBattle();
    bool bossDefeated() const {
        return bossDefeated_;
    }

    std::vector<std::string> rollCardRewards(int count = 3);
    std::vector<std::string> rollRelicRewards(int count = 2);
    bool claimCard(const std::string& id);
    bool claimRelic(const std::string& id);

    int restHealAmount() const;
    void rest();

private:
    GameSession();

    RunState run_;
    RunMap map_;
    Rng rng_;
    std::unique_ptr<BattleEngine> battle_;
    Encounter encounter_;
    bool bossDefeated_ = false;
};

}  // namespace sbire
