#pragma once

#include <string>
#include <vector>
#include "core/BattleTypes.h"

namespace sbire { class BattleState; }

namespace sbireui {
// 一次转换，棋盘和棋子共用。只保存显示需要的值，不持有战斗对象。
struct UnitViewData {
    std::string id;
    std::string name;
    bool isAlly = false;
    bool isBoss = false;
    int hp = 1;
    int maxHp = 1;
    int block = 0;
    int poison = 0;
    int strength = 0;
    bool alive = true;
    std::string intentText;
    sbire::IntentKind intentKind = sbire::IntentKind::Unknown;
    std::string baseImagePath;
    std::string standeeImagePath;
};

std::vector<UnitViewData> makeUnitViews(const sbire::BattleState& state, bool boss);
std::vector<UnitViewData> makeUnitViewsForCoop(const sbire::BattleState& state, bool boss);
}  // namespace sbireui
