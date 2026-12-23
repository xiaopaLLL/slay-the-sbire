#pragma once

#include <cstddef>
#include <string>

#include "coop/CoopTypes.h"

namespace sbire::net {

// 同步修改卡牌、规则或消息字段时更换版本。客户端的纹理包和音量与版本无关。
constexpr int kProtocol = 4;
constexpr int kRules = 1;
constexpr int kContent = 1;
constexpr std::size_t kMaxMessage = 128 * 1024;

enum class Message { Join, Action, Snapshot, Preview, Ping, Leave, Reject };

struct Packet {
    Message type = Message::Ping;
    int protocol = kProtocol;
    int rules = kRules;
    int content = kContent;
    std::string text;
    coop::Command command;
    coop::View view;
    int ack = 0;
    // 仅 Snapshot 使用。view.log 是端口组装出的本地历史，不在网络中编码。
    int logFrom = 0;
    std::vector<std::string> newLogLines;
};

// 日志属于本场战斗，切换节点时从零开始。仅按已确认版本附加，不允许跳行。
Packet snapshot(const play::GameView& previous, coop::View next);
bool restoreLog(const play::GameView& previous, const Packet& packet, coop::View& next);

// 编码含 4 字节大端长度。接收时保留未收齐的数据，允许一次读到多个包。
std::string encode(const Packet& packet);
enum class ReadStatus { Incomplete, Complete, Invalid };
ReadStatus readPacket(std::string& buffer, Packet& packet);

}  // namespace sbire::net
