#pragma once

#include <string>
#include <vector>

#include "core/BattleTypes.h"

namespace sbire {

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
    void recordBattleWon() {
        ++battlesWon_;
    }

private:
    CharacterId character_ = CharacterId::LanternKeeper;
    int maxHp_ = 70;
    int hp_ = 70;
    std::vector<std::string> deck_;
    std::vector<std::string> relics_;
    int cardsAdded_ = 0;
    int battlesWon_ = 0;
};

}  // namespace sbire
