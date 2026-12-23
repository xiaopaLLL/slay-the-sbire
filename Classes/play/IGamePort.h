#pragma once

#include "play/BattleStep.h"
#include "run/GameAction.h"

namespace sbire::play {

// 载入和悬停属于显示层，不进入整局规则，也不能伪装成网络出牌。
struct Loaded {};
struct Preview {
    int token;
};
using Input = std::variant<GameAction, Loaded, Preview>;

enum class Receipt { Accepted, Sent, Rejected };

struct PortUpdate {
    bool pending = false;
    bool interrupted = false;
    std::string message;
    // 一帧可能收到多步。按房主或本机的确认顺序交付，读取后即清空。
    std::vector<BattleStep> steps;
};

class IGamePort {
public:
    virtual ~IGamePort() = default;
    virtual Receipt submit(const Input& input) = 0;
    virtual const GameView& view() const = 0;
    virtual PortUpdate poll() = 0;
};

}  // namespace sbire::play
