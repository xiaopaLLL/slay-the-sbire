#include "run/GameSession.h"

#include <algorithm>
#include <random>
#include <utility>

#include "core/BattleEngine.h"
#include "data/CardLibrary.h"
#include "data/RelicLibrary.h"
#include "run/BattleBuilder.h"

namespace sbire {

GameSession& GameSession::instance() {
    static GameSession session;
    return session;
}

GameSession::GameSession() {
    startNewRun(CharacterId::LanternKeeper);
}

GameSession::~GameSession() = default;

void GameSession::startNewRun(CharacterId character, std::uint32_t seed) {
    const std::uint32_t actualSeed =
        seed != 0 ? seed : static_cast<std::uint32_t>(std::random_device{}());
    rng_ = Rng(actualSeed);
    run_.startNewRun(character);
    map_ = RunMap::generate();
    battle_.reset();
    encounter_ = Encounter{};
    bossDefeated_ = false;
}

bool GameSession::enterNode(int nodeId) {
    if (!map_.canEnter(nodeId)) {
        return false;
    }

    map_.enter(nodeId);
    battle_.reset();
    encounter_ = Encounter{};

    const NodeType type = map_.node(nodeId).type;
    if (type != NodeType::Battle && type != NodeType::Elite && type != NodeType::Boss) {
        return true;
    }

    encounter_ = rollEncounter(type, rng_);
    BattleSetup setup = makeBattleSetup(run_, encounter_, rng_.nextInt(1, 1000000));
    battle_ = std::make_unique<BattleEngine>();
    battle_->start(std::move(setup));
    return true;
}

NodeType GameSession::currentNodeType() const {
    const int current = map_.currentNode();
    return current < 0 ? NodeType::Battle : map_.node(current).type;
}

void GameSession::syncBattleHp() {
    if (battle_) {
        run_.setHp(battle_->state().player().hp());
    }
}

void GameSession::recordBattleWin() {
    run_.recordBattleWon();
    if (encounter_.boss && battle_ && battle_->state().phase() == BattlePhase::Victory) {
        bossDefeated_ = true;
    }
}

std::vector<std::string> GameSession::rollCardRewards(int count) {
    return CardLibrary::rewardChoices(rng_, run_.character(), count);
}

std::vector<std::string> GameSession::rollRelicRewards(int count) {
    std::vector<std::string> pool;
    for (const auto& id : allRelicIds()) {
        if (!run_.hasRelic(id)) {
            pool.push_back(id);
        }
    }
    std::shuffle(pool.begin(), pool.end(), rng_.engine());
    if (count >= 0 && count < static_cast<int>(pool.size())) {
        pool.resize(static_cast<std::size_t>(count));
    }
    return pool;
}

bool GameSession::claimCard(const std::string& id) {
    return run_.addCard(id);
}

bool GameSession::claimRelic(const std::string& id) {
    return run_.addRelic(id);
}

int GameSession::restHealAmount() const {
    return std::max(1, run_.maxHp() * 3 / 10);
}

void GameSession::rest() {
    run_.heal(restHealAmount());
}

}  // namespace sbire
