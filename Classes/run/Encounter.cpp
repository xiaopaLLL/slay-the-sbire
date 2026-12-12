// =============================================================================
// 文件：Classes/run/Encounter.cpp
// 职责：遭遇生成实现。
// 说明：按节点类型生成普通/精英/首领敌人数组，并设置显示名。
// 调用关系：被 ActRunner 和 GameSession 调用，结果传给 BattleBuilder。
// =============================================================================

#include "run/Encounter.h"

#include <string>
#include <vector>

#include "core/Rng.h"
#include "data/EnemyLibrary.h"

namespace sbire {

// 按节点类型生成遭遇：首领单个；普通/精英两个不同普通敌人。
// 精英只给少量生命加成，避免双敌人难度过高。
Encounter rollEncounter(NodeType type, Rng& rng) {
    Encounter encounter;

    if (type == NodeType::Boss) {
        encounter.enemies.push_back({"ember_knight", 0, 0});
        encounter.name = enemyName("ember_knight");
        encounter.boss = true;
        return encounter;
    }

    // 普通/精英战斗固定上两个不同的普通敌人，用来验证多敌人目标选择。
    // 双敌人压力比单敌人高，因此普通战略微下调生命，精英战只给很小的加成。
    const auto normals = normalEnemyIds();
    const int first = rng.nextInt(0, static_cast<int>(normals.size()) - 1);
    const int second = (first + 1) % static_cast<int>(normals.size());

    const int hpBonus = type == NodeType::Elite ? 4 : -8;
    const int strengthBonus = 0;

    encounter.enemies.push_back({normals[static_cast<std::size_t>(first)], hpBonus,
                                 strengthBonus});
    encounter.enemies.push_back({normals[static_cast<std::size_t>(second)], hpBonus,
                                 strengthBonus});
    encounter.name = enemyName(normals[static_cast<std::size_t>(first)]) + " + " +
                     enemyName(normals[static_cast<std::size_t>(second)]);

    if (type == NodeType::Elite) {
        encounter.name = "精英·" + encounter.name;
        encounter.elite = true;
    }
    return encounter;
}

}  // namespace sbire
