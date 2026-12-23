#pragma once

#include <optional>

#include "coop/CoopTypes.h"
#include "play/IGamePort.h"

namespace sbire::coop {

// 大厅有独立的操作码。开局后的网络操作只在这里与页面输入、整局动作互转。
std::optional<Action> encodeAction(const play::Input& input, const play::GameView& view);
std::optional<GameAction> decodeAction(const GameSession& game, Action action);

}  // namespace sbire::coop
