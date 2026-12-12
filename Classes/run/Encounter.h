#pragma once

#include <string>
#include <vector>

#include "run/RunMap.h"

namespace sbire {

class Rng;

// 这里仅保存敌人模板 ID 和数值修正。makeBattleSetup() 按列表位置分配本场实例 ID。
struct EnemySpawn {
    std::string id;  // 例如 ash_wolf。出牌时使用的 enemy_0 则由战斗组装生成。
    int hpBonus = 0;
    int strengthBonus = 0;
};

// 一次遭遇的配置：显示名、敌人列表、精英/首领标记。
struct Encounter {
    std::string name;
    std::vector<EnemySpawn> enemies;
    bool elite = false;
    bool boss = false;
};

Encounter rollEncounter(NodeType type, Rng& rng);

}  // namespace sbire
