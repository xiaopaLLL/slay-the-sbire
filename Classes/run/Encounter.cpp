// =============================================================================
// 文件：Classes/run/Encounter.cpp
// 职责：遭遇生成实现。
// 说明：按节点类型和层数从固定组合池中抽难度带内的敌人组合。
// 调用关系：GameSession/ActRunner 生成本场遭遇，再交给 BattleBuilder 开战。
// =============================================================================

#include "run/Encounter.h"

#include <string>

#include "core/Rng.h"
#include "data/EnemyLibrary.h"
#include "run/EnemyCombinations.h"

namespace sbire {

// 层数只决定目标难度带，随机只发生在带内；精英/Boss 使用独立池。
Encounter rollEncounter(NodeType type, int row, Rng& rng) {
    Encounter encounter;

    if (type != NodeType::Battle && type != NodeType::Elite && type != NodeType::Boss) {
        return encounter;
    }

    EnemyCombinations combinations;
    const EnemyCombination* selected = combinations.selectRandom(rng, type, row);
    if (selected == nullptr || selected->ids.empty()) {
        return encounter;
    }

    encounter.difficulty = selected->tag;
    const int tag = static_cast<int>(selected->tag);

    // 难度带同时决定生命修正和力量修正；数值后续由 Balance.h 接管。
    const int hpBonus = -8 + (tag - 1) * 6;
    const int strengthBonus = tag >= static_cast<int>(DifficultyTag::Elite) ? 1 : 0;

    for (const auto& enemyId : selected->ids) {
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
    if (type == NodeType::Boss) {
        encounter.boss = true;
    }
    return encounter;
}

}  // namespace sbire
