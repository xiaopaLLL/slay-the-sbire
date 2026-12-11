#include "run/BattleBuilder.h"

#include <memory>
#include <string>

#include "core/Card.h"
#include "data/CardLibrary.h"
#include "data/CharacterLibrary.h"
#include "data/EnemyLibrary.h"
#include "data/RelicLibrary.h"
#include "run/RunState.h"

namespace sbire {

BattleSetup makeBattleSetup(const RunState& run, const Encounter& encounter, std::uint32_t seed) {
    BattleSetup setup;
    setup.character = run.character();
    setup.playerName = characterDef(run.character()).name;
    setup.playerMaxHp = run.maxHp();
    setup.playerHp = run.hp();
    setup.seed = seed;

    for (const auto& id : run.deck()) {
        if (auto card = CardLibrary::create(id)) {
            setup.deck.push_back(std::move(card));
        }
    }

    for (std::size_t i = 0; i < encounter.enemies.size(); ++i) {
        const EnemySpawn& spawn = encounter.enemies[i];
        if (auto enemy = createEnemy(spawn.id, "enemy_" + std::to_string(i), spawn.hpBonus,
                                     spawn.strengthBonus)) {
            setup.enemies.push_back(std::move(enemy));
        }
    }

    for (const auto& id : run.relics()) {
        if (auto relic = createRelic(id)) {
            setup.relics.push_back(std::move(relic));
        }
    }

    return setup;
}

}  // namespace sbire
