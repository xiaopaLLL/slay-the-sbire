#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "core/BattleState.h"
#include "core/Card.h"
#include "core/CardPlayQueue.h"
#include "core/Enemy.h"
#include "core/Relic.h"

namespace sbire {

// 一场战斗的初始化参数：角色、血量、牌组、敌人、遗物、随机种子。
struct BattleSetup : PlayerSetup {
    std::vector<std::unique_ptr<Enemy>> enemies;
    std::optional<PlayerSetup> teammate;
};

// 持有本场战斗状态和出牌队列，推进开战、出牌结算和回合切换。
// 界面通过命令提交操作，通过 state() 读取当前战况。
class BattleEngine {
public:
    // 用开战参数创建本场状态，重置队列并开启首个玩家回合。
    void start(BattleSetup setup);

    // 校验出牌，成功后立即移出手牌、扣费，并把卡牌放入队尾等待结算。
    CommandResult playCard(int handIndex, const std::string& targetId);
    // 结算队首一张牌。队列空时可执行等待中的结束回合请求。
    CardPlayStepResult resolveNextCard();
    // 连续推进待处理操作，返回实际结算的牌数。
    int flushPlayQueue();
    // 提交结束回合请求，队列为空时立即执行，有牌时等队列处理完。
    CommandResult endTurn();

    // 双人入口：同一请求内验牌、扣费、完整结算，另一人不会插入牌效中间。
    CommandResult playTeamCard(int seat, int handIndex, const std::string& targetId);
    CommandResult setEnded(int seat, bool ended);

    // 开战成功后读取当前战况。
    const BattleState& state() const {
        return *state_;
    }
    // 查看待结算卡牌及其顺序。
    const CardPlayQueue& playQueue() const {
        return playQueue_;
    }
    // 检查队列里是否还有牌。
    bool hasPendingPlays() const {
        return !playQueue_.empty();
    }
    // 检查结束回合请求是否在等待队列清空。
    bool hasPendingEndTurn() const {
        return pendingEndTurn_;
    }
    // 检查是否还有待结算的牌或等待执行的结束回合。
    bool hasPendingWork() const {
        return !playQueue_.empty() || pendingEndTurn_;
    }
    // 返回空闲、待结算或等待结束回合的状态，供界面显示。
    CardPlayQueueState queueState() const;
    // 检查本场状态是否已成功建立。
    bool started() const {
        return started_ && state_ != nullptr;
    }
    // 检查本场战斗是否进入胜利或失败阶段。
    bool finished() const;

private:
    CommandResult enqueue(int seat, int handIndex, const std::string& targetId);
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
    // 将队列中被取消的牌送进弃牌堆，返回取消的张数。
    int cancelPendingPlays(const std::string& reasonLog);
    // 根据敌人与玩家的存活状态更新胜负阶段。
    void checkBattleEnd();

    std::unique_ptr<BattleState> state_;
    CardPlayQueue playQueue_;  // 已离手并扣费、等待结算的出牌记录。
    bool pendingEndTurn_ = false;  // 有结束回合请求，等队列清空后执行。
    bool started_ = false;
};

}  // namespace sbire
