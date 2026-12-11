#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/Actor.h"
#include "core/BattleTypes.h"
#include "core/Deck.h"
#include "core/Enemy.h"
#include "core/Relic.h"
#include "core/Rng.h"

namespace sbire {

// 一场战斗的全部可变状态。字段私有，只能通过 BattleEngine 修改。
// 敌人用 vector 保存；命令和 UI 一律通过稳定的 actor id 访问，不使用下标。
class BattleState {
public:
    BattleState(CharacterId character, std::string playerName, int playerMaxHp, int playerHp,
                std::vector<std::unique_ptr<Enemy>> enemies,
                std::vector<std::shared_ptr<Card>> deck,
                std::vector<std::unique_ptr<Relic>> relics, std::uint32_t seed);

    BattleState(const BattleState&) = delete;
    BattleState& operator=(const BattleState&) = delete;

    Actor& player() {
        return player_;
    }
    const Actor& player() const {
        return player_;
    }

    std::vector<std::unique_ptr<Enemy>>& enemies() {
        return enemies_;
    }
    const std::vector<std::unique_ptr<Enemy>>& enemies() const {
        return enemies_;
    }

    Enemy* enemy(const std::string& id);
    const Enemy* enemy(const std::string& id) const;

    std::vector<Enemy*> aliveEnemies();
    std::vector<const Enemy*> aliveEnemies() const;
    bool allEnemiesDead() const;
    bool isEnemy(const Actor& actor) const;

    Deck& deck() {
        return deck_;
    }
    const Deck& deck() const {
        return deck_;
    }

    std::vector<std::unique_ptr<Relic>>& relics() {
        return relics_;
    }
    const std::vector<std::unique_ptr<Relic>>& relics() const {
        return relics_;
    }

    CharacterId character() const {
        return character_;
    }
    const std::string& playerName() const {
        return playerName_;
    }

    Rng& rng() {
        return rng_;
    }

    Actor* findActor(const std::string& id);
    const Actor* findActor(const std::string& id) const;
    std::string actorName(const Actor& actor) const;

    int energy() const {
        return energy_;
    }
    void setEnergy(int energy) {
        energy_ = energy;
    }
    bool spendEnergy(int amount);

    BattlePhase phase() const {
        return phase_;
    }
    void setPhase(BattlePhase phase) {
        phase_ = phase;
    }

    int turn() const {
        return turn_;
    }
    void nextTurn() {
        ++turn_;
    }

    void addLog(std::string line);
    const std::vector<std::string>& log() const {
        return log_;
    }

private:
    CharacterId character_ = CharacterId::LanternKeeper;
    std::string playerName_;
    Actor player_;
    std::vector<std::unique_ptr<Enemy>> enemies_;
    Deck deck_;
    std::vector<std::unique_ptr<Relic>> relics_;
    Rng rng_;
    int energy_ = kEnergyPerTurn;
    BattlePhase phase_ = BattlePhase::BattleStart;
    int turn_ = 1;
    std::vector<std::string> log_;
};

}  // namespace sbire
