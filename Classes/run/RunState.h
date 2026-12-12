#pragma once

#include <set>
#include <string>
#include <vector>

#include "core/BattleTypes.h"

namespace sbire {

class BattleState;

// 一整层（Act）的持久状态：角色、生命、牌组、遗物。
// 单场战斗的临时状态在 BattleState 里，战斗结束后只把 hp 带回 RunState。
class RunState {
public:
    RunState();

    void startNewRun(CharacterId character);

    CharacterId character() const {
        return character_;
    }
    int hp() const {
        return hp_;
    }
    int maxHp() const {
        return maxHp_;
    }
    void setHp(int hp);
    void heal(int amount);

    // 营火预览、实际治疗和控制台日志共用此值。满血时返回 0。
    int restHealAmount() const;

    const std::vector<std::string>& deck() const {
        return deck_;
    }
    bool addCard(const std::string& id);

    const std::vector<std::string>& relics() const {
        return relics_;
    }
    bool addRelic(const std::string& id);
    bool hasRelic(const std::string& id) const;

    int cardsAdded() const {
        return cardsAdded_;
    }
    int battlesWon() const {
        return battlesWon_;
    }
    // 同一局的每个地图节点只能进入一次，因此用节点 ID 识别战斗。
    // 首次结算胜利或失败才写回生命，只有胜利才计数。返回 false 表示没有改动。
    bool settleBattle(int nodeId, const BattleState& battle);

private:
    CharacterId character_ = CharacterId::LanternKeeper;
    int maxHp_ = 70;
    int hp_ = 70;
    std::vector<std::string> deck_;
    std::vector<std::string> relics_;
    int cardsAdded_ = 0;
    int battlesWon_ = 0;
    std::set<int> settledBattleNodes_;  // 含胜利和失败，重开后节点 ID 可以重新使用。
};

}  // namespace sbire
