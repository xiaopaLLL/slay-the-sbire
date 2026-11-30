#pragma once

#include <string>
#include <vector>

#include "core/Actor.h"
#include "core/BattleTypes.h"
#include "core/Deck.h"

namespace ember {

// 一场战斗的全部可变状态。字段私有，只能通过 BattleEngine 修改。
class BattleState {
public:
    BattleState();

    Actor& player() { return player_; }
    const Actor& player() const { return player_; }
    Actor& enemy() { return enemy_; }
    const Actor& enemy() const { return enemy_; }

    Actor* findActor(const std::string& id);
    const Actor* findActor(const std::string& id) const;

    Deck& deck() { return deck_; }
    const Deck& deck() const { return deck_; }

    int energy() const { return energy_; }
    void setEnergy(int energy) { energy_ = energy; }
    bool spendEnergy(int amount);

    BattlePhase phase() const { return phase_; }
    void setPhase(BattlePhase phase) { phase_ = phase; }

    int turn() const { return turn_; }
    void nextTurn() { ++turn_; }

    void addLog(std::string line);
    const std::vector<std::string>& log() const { return log_; }

private:
    Actor player_{"player", 70};
    Actor enemy_{"enemy", 44};
    Deck deck_;
    int energy_ = 3;
    BattlePhase phase_ = BattlePhase::BattleStart;
    int turn_ = 1;
    std::vector<std::string> log_;
};

}  // namespace ember
