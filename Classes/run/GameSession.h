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

// 整局只处在一个阶段。战斗内部的玩家回合、敌方行动等仍由 BattlePhase 管理。
enum class RunPhase {
    Map,          // 只有在地图上才能进入下一节点。
    Battle,       // 已成功开战，等待首次结算。
    Reward,       // 普通或精英胜利，选一张牌或跳过。
    RelicReward,  // 精英战的选牌已结束，还需发放一件遗物。
    Rest,         // 休息或直接离开。
    Treasure,     // 拾取一件遗物或直接离开，空宝箱也能离开。
    Victory,      // 击败首领。终局只能通过开新局重置。
    Defeat,
};

// 两种入口的遗物选择方式不同，候选生成、校验与消耗都由同一个会话类负责。
enum class RelicOffer { Single, ChooseFromTwo };

class GameSession {
public:
    // 图形版各场景共享一个实例。控制台和测试按指定种子独立构造，包含种子 0。
    static GameSession& instance();
    GameSession(CharacterId character, std::uint32_t seed, RelicOffer offer = RelicOffer::Single);
    GameSession(const GameSession&) = delete;
    GameSession& operator=(const GameSession&) = delete;
    ~GameSession();

    // 保留图形版约定，省略种子或传 0 时随机开局。重开清除战斗和所有未领候选。
    void startNewRun(CharacterId character, std::uint32_t seed = 0);

    // 外部只读进度与地图，避免绕过阶段校验直接治疗、加牌或移动。
    RunPhase phase() const { return phase_; }
    const RunState& run() const { return run_; }
    const RunMap& map() const { return map_; }
    const Encounter& encounter() const { return encounter_; }
    NodeType currentNodeType() const;
    bool bossDefeated() const { return phase_ == RunPhase::Victory; }

    // 路线和阶段都合法才尝试进房。战斗准备失败时保留原位置、引擎和随机数序列。
    bool enterNode(int nodeId);

    // 结算后暂时保留引擎供转场动画读取。下一次成功进房或重开后旧引用失效。
    bool hasBattle() const;
    BattleEngine& battle() { return *battle_; }
    const BattleEngine& battle() const { return *battle_; }
    bool settleBattle();

    // 候选由会话一次生成，反复查看不重抽。确认后列表会清空，跨调用保留 ID 要复制。
    const std::vector<std::string>& cardRewards() const { return cardRewards_; }
    const std::vector<std::string>& relicRewards() const { return relicRewards_; }
    bool claimCard(const std::string& id);
    bool skipCardReward();
    bool claimRelic(const std::string& id);

    // 休息与直接离开都会结束房间。离开只适用于营火和宝箱，不能跳过精英遗物。
    int restHealAmount() const;
    bool rest();
    bool leaveRoom();

private:
    // 在胜利结算或进入宝箱时准备遗物。选牌和跳过共用同一条后续分支。
    void prepareRelics();
    void finishCardReward();

    RunState run_;
    RunMap map_;
    Rng rng_;
    std::unique_ptr<BattleEngine> battle_;
    Encounter encounter_;
    RunPhase phase_ = RunPhase::Map;
    RelicOffer offer_;
    std::vector<std::string> cardRewards_;
    std::vector<std::string> relicRewards_;
};

}  // namespace sbire
