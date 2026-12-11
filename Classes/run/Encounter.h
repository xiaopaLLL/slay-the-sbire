#pragma once

#include <string>

#include "run/RunMap.h"

namespace sbire {

class Rng;

// 一次遭遇的配置：显示名、敌人模板、精英加成。
struct Encounter {
    std::string name;
    std::string enemyId;
    bool elite = false;
    bool boss = false;
    int hpBonus = 0;
    int strengthBonus = 0;
};

Encounter rollEncounter(NodeType type, Rng& rng);

}  // namespace sbire
