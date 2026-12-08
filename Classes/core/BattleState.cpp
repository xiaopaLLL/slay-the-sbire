#include "core/BattleState.h"

#include <utility>

#include "core/Card.h"

namespace ember {

BattleState::BattleState(CharacterId character,
                         std::string playerName,
                         int playerMaxHp,
                         int playerHp,
                         std::unique_ptr<Enemy> enemy,
                         std::vector<std::shared_ptr<Card>> deck,
                         std::vector<std::unique_ptr<Relic>> relics,
                         std::uint32_t seed)
    : character_(character),
      playerName_(std::move(playerName)),
      player_("player", playerMaxHp, playerHp),
      enemy_(std::move(enemy)),
      relics_(std::move(relics)),
      rng_(seed) {
    for (auto& card : deck) {
        deck_.addCard(std::move(card));
    }
}

Actor* BattleState::findActor(const std::string& id) {
    if (player_.id() == id) {
        return &player_;
    }
    if (enemy_ && enemy_->id() == id) {
        return enemy_.get();
    }
    return nullptr;
}

const Actor* BattleState::findActor(const std::string& id) const {
    if (player_.id() == id) {
        return &player_;
    }
    if (enemy_ && enemy_->id() == id) {
        return enemy_.get();
    }
    return nullptr;
}

std::string BattleState::actorName(const Actor& actor) const {
    if (actor.id() == player_.id()) {
        return playerName_;
    }
    return enemy_ ? enemy_->name() : "敌人";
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

}  // namespace ember
