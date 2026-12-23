#pragma once

#include "core/Rng.h"
#include "run/RoomState.h"
#include "run/RunState.h"

namespace sbire::rooms {

using Party = std::vector<RunState>;
using RewardRngs = std::array<Rng, kMaxPlayers>;

// 只处理已经收齐的选择。分配先在副本完成，任何一项写入失败都保留原进度与随机序列。
int resolveVote(const Picks& votes, Rng& draws, std::string& notice);
void rest(Party& party, const Picks& targets, std::string& notice);
void rescue(Party& party, std::string& notice);
ItemIds offerRelics(const Party& party, std::size_t limit, Rng& rng);
bool awardTreasure(Party& party, const TreasureRoom& room, Rng& draws, std::string& notice);
bool awardCards(Party& party, const CardRoom& room, bool elite, RewardRngs& rewards,
                std::string& notice);

}  // namespace sbire::rooms
