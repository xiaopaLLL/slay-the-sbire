#include "run/BattleBuilder.h"

#include <memory>
#include <string>

#include "core/Card.h"
#include "data/CardLibrary.h"
#include "data/CharacterLibrary.h"
#include "data/EnemyLibrary.h"
#include "data/RelicLibrary.h"
#include "run/RunState.h"

namespace ember {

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

    setup.enemy = createEnemy(encounter.enemyId, encounter.hpBonus, encounter.strengthBonus);

    for (const auto& id : run.relics()) {
        if (auto relic = createRelic(id)) {
            setup.relics.push_back(std::move(relic));
        }
    }

    return setup;
}

}  // namespace ember
