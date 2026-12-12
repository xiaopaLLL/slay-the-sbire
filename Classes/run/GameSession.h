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

    // 传 0 时随机选种子。重开会销毁旧战斗，场景不能继续持有原来的引擎指针。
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

    // 节点不可达时返回 false，保留原进度。成功时先切换节点，再按类型准备战斗。
    // Start、Rest、Treasure 也可成功进入，此时没有 BattleEngine。
    bool enterNode(int nodeId);
    NodeType currentNodeType() const;
    const Encounter& encounter() const {
        return encounter_;
    }

    // hasBattle() 只检查引擎对象存在。读取 state() 还要求引擎已成功 start()。
    // 返回的引用只借给当前场景，下一次成功 enterNode() 或重开都会使它失效。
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

    // roll 消耗本局的随机数，返回候选 ID。场景保存这次结果，刷新界面时不要重抽。
    std::vector<std::string> rollCardRewards(int count = 3);
    std::vector<std::string> rollRelicRewards(int count = 2);
    // claim 直接转交 RunState。场景从本次候选取 ID，并负责防止玩家重复领取。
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
