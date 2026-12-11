#pragma once

#include <string>
#include <vector>

#include "run/RunMap.h"

namespace sbire {

class Rng;

// 一个敌人的生成参数：模板 ID + 该场战斗中的唯一 actorId。
struct EnemySpawn {
    std::string id;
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
