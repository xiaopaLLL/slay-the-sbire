#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace sbire::coop {

constexpr int kSeats = 2;

enum class ActionKind {
    PlayCard = 1,
    EndTurn = 2,
};

struct LobbyPlayer {
    std::string name;
    int role = -1;
    bool ready = false;
};

struct LobbyState {
    std::array<LobbyPlayer, kSeats> players;
    int host = 0;
};

struct StartConfig {
    std::uint32_t seed = 0;
    std::array<int, kSeats> roles{{-1, -1}};
    std::array<std::string, kSeats> names;
};

// 网络信封里的动作。seq 由房主分配，不进入规则函数。
struct Action {
    ActionKind kind = ActionKind::PlayCard;
    int seat = 0;
    int handToken = -1;
    std::string targetId;
};

}  // namespace sbire::coop
