#include "coop/CoopSession.h"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "core/BattleEngine.h"
#include "core/BattleState.h"
#include "core/BattleTypes.h"
#include "core/Deck.h"
#include "core/Enemy.h"
#include "data/CharacterLibrary.h"
#include "run/BattleBuilder.h"
#include "run/Encounter.h"
#include "run/RunState.h"

namespace sbire::coop {
namespace {

std::string hashState(const BattleState& state) {
    std::uint64_t hash = 1469598103934665603ULL;
    const auto mix = [&hash](std::uint64_t value) {
        hash ^= value;
        hash *= 1099511628211ULL;
    };
    const auto mixString = [&mix](const std::string& value) {
        for (const unsigned char c : value) {
            mix(c);
        }
        mix(0xFF);
    };

    mix(static_cast<int>(state.phase()));
    mix(static_cast<std::uint64_t>(state.turn()));
    mix(static_cast<std::uint64_t>(state.playerCount()));
    mix(state.log().size());
    for (int seat = 0; seat < state.playerCount(); ++seat) {
        const auto& player = state.participant(seat);
        mix(player.actor.hp());
        mix(player.actor.maxHp());
        mix(player.actor.block());
        mix(player.actor.status(StatusType::Poison));
        mix(player.actor.status(StatusType::Strength));
        mix(player.energy);
        mix(player.cardsPlayed);
        mix(player.ended ? 1 : 0);
        mix(player.relics.size());
        mix(player.deck.drawPileSize());
        mix(player.deck.discardPileSize());
        mix(player.deck.handSize());
        for (int i = 0; i < player.deck.handSize(); ++i) {
            mix(player.deck.entryAt(i));
            const auto& card = player.deck.hand()[static_cast<std::size_t>(i)];
            mixString(card ? card->id() : std::string());
        }
    }
    for (const auto& enemy : state.enemies()) {
        if (!enemy) {
            mix(0);
            continue;
        }
        mix(enemy->hp());
        mix(enemy->maxHp());
        mix(enemy->block());
        mix(enemy->status(StatusType::Poison));
        mix(enemy->status(StatusType::Strength));
        mix(enemy->intentIndex());
        mix(static_cast<int>(enemy->intent().kind));
        mix(enemy->intent().damage);
        mix(enemy->intent().block);
        mix(enemy->intent().hits);
        mixString(enemy->id());
    }
    return std::to_string(hash);
}

}  // namespace

CoopSession::CoopSession(int seat, bool hosting, const std::string& name)
    : seat_(seat), hosting_(hosting) {
    lobby_.host = 0;
    if (seat >= 0 && seat < kSeats) {
        lobby_.players[seat].name = name;
    }
}

bool CoopSession::setRole(int role) {
    if (seat_ < 0 || seat_ >= kSeats || role < -1 || role > 1) {
        return false;
    }
    auto& player = lobby_.players[seat_];
    if (player.role == role) {
        return true;
    }
    player.role = role;
    player.ready = false;
    ++lobbyRevision_;
    return true;
}

bool CoopSession::setReady(bool ready) {
    if (seat_ < 0 || seat_ >= kSeats) {
        return false;
    }
    auto& player = lobby_.players[seat_];
    if (player.role < 0) {
        player.ready = false;
        return false;
    }
    if (player.ready == ready) {
        return true;
    }
    player.ready = ready;
    ++lobbyRevision_;
    return true;
}

bool CoopSession::canStart() const {
    if (!hosting_) {
        return false;
    }
    for (const auto& player : lobby_.players) {
        if (player.role < 0 || !player.ready) {
            return false;
        }
    }
    return true;
}

StartConfig CoopSession::makeStartConfig(std::uint32_t seed) const {
    StartConfig config;
    config.seed = seed;
    for (int i = 0; i < kSeats; ++i) {
        config.roles[i] = lobby_.players[i].role;
        config.names[i] = lobby_.players[i].name;
    }
    return config;
}

bool CoopSession::start(const StartConfig& config) {
    if (battle_ && battle_->started()) {
        return true;
    }
    for (int role : config.roles) {
        if (role < 0 || role > 1) {
            return false;
        }
    }

    RunState firstRun;
    firstRun.startNewRun(static_cast<CharacterId>(config.roles[0]));
    RunState secondRun;
    secondRun.startNewRun(static_cast<CharacterId>(config.roles[1]));

    Encounter encounter;
    encounter.name = "联机试炼";
    encounter.enemies.push_back(EnemySpawn{"ash_wolf", 0, 0});

    auto first = makeBattleSetup(firstRun, encounter, config.seed);
    auto second = makeBattleSetup(secondRun, encounter, config.seed ^ 0x9e3779b9u);
    first.playerName = config.names[0].empty() ? characterDef(first.character).name : config.names[0];
    second.playerName =
        config.names[1].empty() ? characterDef(second.character).name : config.names[1];
    first.teammate.emplace(static_cast<PlayerSetup&&>(second));

    auto engine = std::make_unique<BattleEngine>();
    engine->start(std::move(first));
    if (!engine->started()) {
        return false;
    }
    battle_ = std::move(engine);
    ++battleRevision_;
    return true;
}

bool CoopSession::submitAction(const Action& action, CommandResult& result) {
    if (!battle_ || !battle_->started()) {
        result = CommandResult::fail("战斗尚未开始");
        return false;
    }
    if (action.seat < 0 || action.seat >= battle_->state().playerCount()) {
        result = CommandResult::fail("座位无效");
        return false;
    }

    if (action.kind == ActionKind::EndTurn) {
        result = battle_->setEnded(action.seat, true);
    } else if (action.kind == ActionKind::PlayCard) {
        const auto& player = battle_->state().participant(action.seat);
        int handIndex = -1;
        for (int i = 0; i < player.deck.handSize(); ++i) {
            if (player.deck.entryAt(i) == action.handToken) {
                handIndex = i;
                break;
            }
        }
        if (handIndex < 0) {
            result = CommandResult::fail("手牌已变化，请重新选择");
            return false;
        }
        result = battle_->playTeamCard(action.seat, handIndex, action.targetId);
    } else {
        result = CommandResult::fail("未知动作");
        return false;
    }

    if (!result.ok) {
        return false;
    }
    ++battleRevision_;
    return true;
}

std::string CoopSession::stateHash() const {
    if (!battle_ || !battle_->started()) {
        return {};
    }
    return hashState(battle_->state());
}

void CoopSession::setPlayer(int seat, const std::string& name, int role, bool ready) {
    if (seat < 0 || seat >= kSeats) {
        return;
    }
    auto& player = lobby_.players[seat];
    player.name = name;
    if (player.role != role) {
        player.role = role;
        player.ready = false;
    }
    player.ready = ready && player.role >= 0;
    ++lobbyRevision_;
}

}  // namespace sbire::coop
