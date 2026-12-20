#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "coop/CoopTypes.h"

namespace sbire::net {

constexpr int kProtocol = 2;
constexpr int kRules = 1;
constexpr int kContent = 1;
constexpr std::size_t kMaxMessage = 128 * 1024;

enum class Message {
    Hello = 1,
    Welcome = 2,
    Lobby = 3,
    LobbyUpdate = 4,
    Start = 5,
    ActionRequest = 6,
    Action = 7,
    Reject = 8,
    Hash = 9,
    Ping = 10,
    Leave = 11,
};

// 只描述交换的数据；不包含 BattleEngine / BattleState / Scene 指针。
struct Packet {
    Message type = Message::Ping;
    int protocol = kProtocol;
    int seat = -1;
    std::string name;
    int role = -1;
    bool ready = false;
    std::array<int, coop::kSeats> roles{{-1, -1}};
    std::array<std::string, coop::kSeats> names;
    std::array<bool, coop::kSeats> readies{{false, false}};
    std::uint32_t seed = 0;
    int seq = 0;
    int actionKind = 0;
    int handToken = -1;
    std::string targetId;
    std::string hash;
    std::string text;
};

// 编码含 4 字节大端长度。接收时保留未收齐的数据，允许一次读到多个包。
std::string encode(const Packet& packet);
enum class ReadStatus { Incomplete, Complete, Invalid };
ReadStatus readPacket(std::string& buffer, Packet& packet);

}  // namespace sbire::net
