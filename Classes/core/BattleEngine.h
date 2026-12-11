#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/BattleState.h"
#include "core/Card.h"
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
// UI / 网络层只能调用 playCard / endTurn，然后读取 state() 或订阅日志。
class BattleEngine {
public:
    void start(BattleSetup setup);

    CommandResult playCard(int handIndex, const std::string& targetId);
    CommandResult endTurn();

    const BattleState& state() const {
        return *state_;
    }
    bool started() const {
        return started_ && state_ != nullptr;
    }
    bool finished() const;

private:
    void beginPlayerTurn();
    void beginEnemyTurn();
    void executeEnemyIntent(Enemy& enemy);
    void refreshEnemyIntents();
    void triggerRelics(RelicTrigger trigger, const Card* card = nullptr,
                       const std::string& targetId = {});
    void checkBattleEnd();

    std::unique_ptr<BattleState> state_;
    bool started_ = false;
};

}  // namespace sbire
