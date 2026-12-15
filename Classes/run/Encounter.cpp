// =============================================================================
// 文件：Classes/run/Encounter.cpp
// 职责：遭遇生成实现。
// 说明：按节点类型生成普通/精英/首领敌人数组，并设置显示名。
// 调用关系：GameSession 生成本场遭遇，再交给 BattleBuilder 校验和开战。
// =============================================================================

#include "run/Encounter.h"

#include <string>

#include "core/Rng.h"
#include "data/EnemyLibrary.h"
#include "run/EnemyCombinations.h"

namespace sbire {

// 按节点类型生成遭遇：首领单独出场，普通和精英战从固定敌人组合中抽取。
// 精英只给少量生命加成，避免双敌人难度过高。
Encounter rollEncounter(NodeType type, Rng& rng) {
    Encounter encounter;

    if (type == NodeType::Boss) {
        encounter.enemies.push_back({"ember_knight", 0, 0});
        encounter.name = enemyName("ember_knight");
        encounter.boss = true;
        return encounter;
    }

    // 非战斗节点不生成敌人。空遭遇由 createBattle 拒绝，不消耗无效的随机下标。
    if (type != NodeType::Battle && type != NodeType::Elite) {
        return encounter;
    }

    EnemyCombinations enemyCombinations;
    const auto* selectedEnemies = enemyCombinations.selectRandom(rng);
    if (selectedEnemies == nullptr) {
        return encounter;
    }

    const int hpBonus = type == NodeType::Elite ? 4 : -8;
    const int strengthBonus = 0;

    for (const auto& enemyId : *selectedEnemies) {
        encounter.enemies.push_back({enemyId, hpBonus, strengthBonus});
        if (!encounter.name.empty()) {
            encounter.name += " + ";
        }
        encounter.name += enemyName(enemyId);
    }

    if (type == NodeType::Elite) {
        encounter.name = "精英·" + encounter.name;
        encounter.elite = true;
    }
    return encounter;
}

}  // namespace sbire
