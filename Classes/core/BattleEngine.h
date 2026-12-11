#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/BattleState.h"
#include "core/Card.h"
#include "core/CardPlayQueue.h"
#include "core/Enemy.h"
#include "core/Relic.h"

namespace sbire {

// 一场战斗的初始化参数：角色、血量、牌组、敌人、遗物、随机种子。
struct BattleSetup {
    CharacterId character = CharacterId::LanternKeeper;
    std::string playerName = "守灯人";
    int playerMaxHp = 70;
    int playerHp = 70;
    std::vector<std::shared_ptr<Card>> deck;
    std::vector<std::unique_ptr<Enemy>> enemies;
    std::vector<std::unique_ptr<Relic>> relics;
    std::uint32_t seed = 12345;
};

// 战斗引擎：唯一允许修改 BattleState 的入口。
// UI / 网络层只能调用 playCard / resolveNextCard / endTurn，然后读取 state() 或订阅日志。
class BattleEngine {
public:
    void start(BattleSetup setup);

    // 异步出牌：校验通过后立即离手并扣除能量，卡牌压入待结算队列，等待步进结算。
    CommandResult playCard(int handIndex, const std::string& targetId);
    // 推进待结算队列一步：若队列非空则结算队首 1 张卡牌；否则若挂起了结束回合则执行。
    CardPlayStepResult resolveNextCard();
    // 连续推进直至队列清空且挂起的结束回合执行完毕，返回实际结算的卡牌张数。
    int flushPlayQueue();
    // 结束回合：队列为空时立即执行；队列非空时记录挂起标记，待队列结算完毕后自动触发。
    CommandResult endTurn();

    const BattleState& state() const {
        return *state_;
    }
    const CardPlayQueue& playQueue() const {
        return playQueue_;
    }
    bool hasPendingPlays() const {
        return !playQueue_.empty();
    }
    bool hasPendingEndTurn() const {
        return pendingEndTurn_;
    }
    bool hasPendingWork() const {
        return !playQueue_.empty() || pendingEndTurn_;
    }
    CardPlayQueueState queueState() const;
    bool started() const {
        return started_ && state_ != nullptr;
    }
    bool finished() const;

private:
    void beginPlayerTurn();
    void executeEndTurnNow();
    void beginEnemyTurn();
    void executeEnemyIntent(Enemy& enemy);
    void refreshEnemyIntents();
    void triggerRelics(RelicTrigger trigger, const Card* card = nullptr,
                       const std::string& targetId = {});
    int cancelPendingPlays(const std::string& reasonLog);
    void checkBattleEnd();

    std::unique_ptr<BattleState> state_;
    CardPlayQueue playQueue_;
    bool pendingEndTurn_ = false;
    bool started_ = false;
};

}  // namespace sbire
