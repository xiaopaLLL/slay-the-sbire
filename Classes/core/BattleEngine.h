#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "core/BattleState.h"
#include "core/Card.h"
#include "core/Enemy.h"
#include "core/Relic.h"

namespace sbire {

// 一场战斗的初始化参数：角色、血量、牌组、敌人、遗物、随机种子。
struct BattleSetup : PlayerSetup {
    std::vector<std::unique_ptr<Enemy>> enemies;
    std::optional<PlayerSetup> teammate;
};

// 所有席位共用同一套同步结算。一次成功调用结束时，牌效、回合和胜负都已确定。
class BattleEngine {
public:
    void start(BattleSetup setup);

    // 已经倒下的已知目标仅允许单机连续攻击时改选。无效编号始终拒绝。
    CommandResult playCard(int seat, int handIndex, std::string targetId);
    // 最后一位存活玩家结束行动时立即执行敌方回合。双人可提前恢复行动。
    CommandResult setEnded(int seat, bool ended);

    // 每次操作只保留该步的事件，防止无人播放时持续积累。
    const std::vector<BattleEvent>& events() const {
        return events_;
    }

    // 开战成功后读取当前战况。
    const BattleState& state() const {
        return *state_;
    }
    // 检查本场状态是否已成功建立。
    bool started() const {
        return started_ && state_ != nullptr;
    }
    // 检查本场战斗是否进入胜利或失败阶段。
    bool finished() const;

private:
    // 只在校验通过、卡牌离手后调用。来源和实际目标均已确定。
    void resolveCard(BattlePlayer& player, const std::shared_ptr<Card>& card,
                     const std::string& targetId, int token);
    // 按回合与角色规则处理玩家护盾，再恢复能量并抽牌。
    void beginPlayerTurn();
    // 切入敌方阶段，依次处理手牌、回合结束遗物和玩家中毒。
    void executeEndTurnNow();
    // 处理存活敌人的行动与中毒，战斗继续时开启下一回合。
    void beginEnemyTurn();
    // 结算一名敌人已经规划好的意图，再推进它的行动序号。
    void executeEnemyIntent(Enemy& enemy);
    // 根据当前战况更新所有存活敌人的意图。
    void refreshEnemyIntents(const BattlePlayer* source = nullptr);
    // 按获得顺序分发遗物回调，出牌时同时传入卡牌和结算目标。
    void triggerRelics(BattlePlayer& owner, RelicTrigger trigger, const Card* card = nullptr,
                       const std::string& targetId = {});
    // 根据敌人与玩家的存活状态更新胜负阶段。
    void checkBattleEnd();

    void recordFalls();
    std::vector<std::string> fallen_;
    std::vector<BattleEvent> events_;
    std::unique_ptr<BattleState> state_;
    bool started_ = false;
};

}  // namespace sbire
