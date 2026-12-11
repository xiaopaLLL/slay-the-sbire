#include "core/BattleState.h"

#include <algorithm>
#include <utility>

#include "core/Card.h"

namespace sbire {

BattleState::BattleState(CharacterId character, std::string playerName, int playerMaxHp,
                         int playerHp, std::vector<std::unique_ptr<Enemy>> enemies,
                         std::vector<std::shared_ptr<Card>> deck,
                         std::vector<std::unique_ptr<Relic>> relics, std::uint32_t seed)
    : character_(character),
      playerName_(std::move(playerName)),
      player_("player", playerMaxHp, playerHp),
      enemies_(std::move(enemies)),
      relics_(std::move(relics)),
      rng_(seed) {
    for (auto& card : deck) {
        deck_.addCard(std::move(card));
    }
}

Enemy* BattleState::enemy(const std::string& id) {
    for (auto& enemy : enemies_) {
        if (enemy && enemy->id() == id) {
            return enemy.get();
        }
    }
    return nullptr;
}

const Enemy* BattleState::enemy(const std::string& id) const {
    for (const auto& enemy : enemies_) {
        if (enemy && enemy->id() == id) {
            return enemy.get();
        }
    }
    return nullptr;
}

std::vector<Enemy*> BattleState::aliveEnemies() {
    std::vector<Enemy*> result;
    for (auto& enemy : enemies_) {
        if (enemy && enemy->alive()) {
            result.push_back(enemy.get());
        }
    }
    return result;
}

std::vector<const Enemy*> BattleState::aliveEnemies() const {
    std::vector<const Enemy*> result;
    for (const auto& enemy : enemies_) {
        if (enemy && enemy->alive()) {
            result.push_back(enemy.get());
        }
    }
    return result;
}

bool BattleState::allEnemiesDead() const {
    for (const auto& enemy : enemies_) {
        if (enemy && enemy->alive()) {
            return false;
        }
    }
    return true;
}

bool BattleState::isEnemy(const Actor& actor) const {
    return enemy(actor.id()) != nullptr;
}

Actor* BattleState::findActor(const std::string& id) {
    if (player_.id() == id) {
        return &player_;
    }
    if (Enemy* target = enemy(id)) {
        return target;
    }
    return nullptr;
}

const Actor* BattleState::findActor(const std::string& id) const {
    if (player_.id() == id) {
        return &player_;
    }
    if (const Enemy* target = enemy(id)) {
        return target;
    }
    return nullptr;
}

std::string BattleState::actorName(const Actor& actor) const {
    if (actor.id() == player_.id()) {
        return playerName_;
    }
    if (const Enemy* target = enemy(actor.id())) {
        return target->name();
    }
    return "敌人";
}

bool BattleState::spendEnergy(int amount) {
    if (amount < 0 || energy_ < amount) {
        return false;
    }
    energy_ -= amount;
    return true;
}

void BattleState::addLog(std::string line) {
    log_.push_back(std::move(line));
}

}  // namespace sbire
