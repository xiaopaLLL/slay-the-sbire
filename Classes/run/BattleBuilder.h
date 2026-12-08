#pragma once

#include <cstdint>

#include "core/BattleEngine.h"
#include "run/Encounter.h"

namespace ember {

class RunState;

// 把“整局状态 + 一次遭遇”组装成 BattleSetup。
// 控制台和图形界面共用，避免两边各写一份牌组/遗物拷贝逻辑。
BattleSetup makeBattleSetup(const RunState& run, const Encounter& encounter, std::uint32_t seed);

}  // namespace ember
