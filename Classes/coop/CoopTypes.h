#pragma once

#include "play/GameView.h"

namespace sbire::coop {

using play::EnemyView;
using play::HandCard;
using play::PlayerView;
using play::Stage;
using play::terminal;
constexpr int kSeats = kMaxPlayers;
enum class Op { Select, Ready, Start, Vote, Loaded, Play, End, Resume, Choose, Hover };

// value 按操作代表角色、准备状态、节点、本次入手编号或候选编号。-1 表示跳过或移开。
// seat 由房主的连接提供，永远不从发来的命令中读取。
struct Action {
    Op op = Op::Ready;
    int value = -1;
    int target = -1;
};

struct Command {
    int room = 0;
    int step = 0;
    int turn = 0;
    int number = 0;
    Action action;
};

// 房间号和步骤只属于联机信封。
struct View : play::GameView {
    int room = 0;
    int step = 0;
    Command command(int number, Action action) const {
        return {room, step, turn, number, action};
    }
};

}  // namespace sbire::coop
