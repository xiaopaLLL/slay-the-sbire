#pragma once

#include <cstdint>
#include <memory>

#include "core/BattleEngine.h"
#include "run/Encounter.h"

namespace sbire {

class RunState;

// 把“整局状态 + 一次遭遇”组装成 BattleSetup。
// 控制台和图形界面共用，避免两边各写一份牌组/遗物拷贝逻辑。
BattleSetup makeBattleSetup(const RunState& run, const Encounter& encounter, std::uint32_t seed);

// 正式进入战斗使用这个入口。准备不完整时返回空指针，调用方仍可保留原来的房间。
// 传入队友时用两份个人进度和同一份遭遇开局。
std::unique_ptr<BattleEngine> createBattle(const RunState& run, const Encounter& encounter,
                                           std::uint32_t seed, const RunState* teammate = nullptr);

}  // namespace sbire
