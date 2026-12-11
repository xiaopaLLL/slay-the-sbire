#include "run/Encounter.h"

#include <string>
#include <vector>

#include "core/Rng.h"
#include "data/EnemyLibrary.h"

namespace sbire {

Encounter rollEncounter(NodeType type, Rng& rng) {
    Encounter encounter;

    if (type == NodeType::Boss) {
        encounter.enemyId = "ember_knight";
        encounter.name = enemyName(encounter.enemyId);
        encounter.boss = true;
        return encounter;
    }

    const auto normals = normalEnemyIds();
    const int index = rng.nextInt(0, static_cast<int>(normals.size()) - 1);
    encounter.enemyId = normals[static_cast<std::size_t>(index)];
    encounter.name = enemyName(encounter.enemyId);

    if (type == NodeType::Elite) {
        encounter.name = "精英·" + encounter.name;
        encounter.elite = true;
        encounter.hpBonus = 20;
        encounter.strengthBonus = 1;
    }
    return encounter;
}

}  // namespace sbire
