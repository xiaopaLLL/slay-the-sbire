#pragma once

#include <cstdint>
#include <iosfwd>
#include <memory>
#include <string>

#include "core/Rng.h"
#include "run/RunMap.h"
#include "run/RunState.h"

namespace sbire {

class BattleEngine;
struct Encounter;

// 一层（Act）的流程控制器（无图形界面版）：
// 沿分支地图选择节点 → 战斗 / 营火 / 宝箱 → 战后选卡 → 最终击败首领。
class ActRunner {
public:
    ActRunner(std::istream& in, std::ostream& out, bool autoPlay, std::uint32_t seed,
              CharacterId character = CharacterId::LanternKeeper);
    ~ActRunner();

    bool run();

private:
    bool runBattle(const Encounter& encounter);
    void printMap() const;
    void printBattle(const Encounter& encounter) const;
    void offerCardReward();
    void offerRelicReward(const std::string& source);
    bool claimRelic(const std::string& id);
    int readChoice(int min, int max);
    int chooseAutoCard() const;
    std::string firstAliveEnemyId() const;
    std::string describeNode(int id) const;

    std::istream& in_;
    std::ostream& out_;
    bool autoPlay_ = false;
    RunState run_;
    RunMap map_;
    Rng rng_;
    std::unique_ptr<BattleEngine> engine_;
};

}  // namespace sbire
