#pragma once

#include <array>
#include <string>
#include <vector>

#include "core/BattleTypes.h"
#include "run/RunMap.h"

namespace sbire::coop {

constexpr int kSeats = 2;
enum class Stage { Lobby, Map, Loading, Battle, Reward, Treasure, Rest, Victory, Defeat };
enum class Op { Select, Ready, Start, Vote, Loaded, Play, End, Resume, Choose, Hover };

inline bool terminal(Stage stage) {
    return stage == Stage::Victory || stage == Stage::Defeat;
}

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

struct PlayerView {
    std::string name;
    int role = -1;
    bool ready = false;  // 已准备、已载入或已完成本房间选择
    bool ended = false;
    int hp = 0;
    int maxHp = 0;
    int block = 0;
    int poison = 0;
    int strength = 0;
    int energy = 0;
    int played = 0;
    int handSize = 0;
    int deckSize = 0;
    int draw = 0;
    int discard = 0;
    int wins = 0;
    std::vector<std::string> relics;
};

struct EnemyView {
    std::string type;
    std::string name;
    std::string intent;
    IntentKind kind = IntentKind::Unknown;
    int incoming = 0;  // 此敌人对每名存活玩家的总攻击，含力量与段数
    int hp = 0;
    int maxHp = 0;
    int block = 0;
    int poison = 0;
    int strength = 0;
};

struct HandCard {
    std::string id;
    int token = 0;  // 只供本人使用。本场唯一，离手即失效。
};

// 只含指定接收者允许看到的数据。不传种子、牌堆顺序、队友手牌和私人奖励。
struct View {
    int self = 0;
    int room = 0;
    int step = 0;
    int revision = 0;
    Stage stage = Stage::Lobby;
    int turn = 0;
    int node = -1;
    int selection = -1;
    std::array<PlayerView, kSeats> players;
    std::vector<MapNode> map;
    std::vector<int> route;
    std::vector<HandCard> hand;
    std::vector<EnemyView> enemies;
    std::vector<std::string> choices;
    std::vector<std::string> log;
    std::string encounter;
    std::string notice;   // 上一次分配、治疗、投票或救援结果
    std::string preview;  // 对方正在展示的公开卡牌模板
    int actor = -1;
    int target = -1;
    std::string playedCard;

    const PlayerView& me() const {
        return players[self];
    }
    const PlayerView& other() const {
        return players[1 - self];
    }
    bool canAct() const {
        return stage == Stage::Battle && me().hp > 0 && !me().ended;
    }
    Command command(int number, Action action) const {
        return {room, step, turn, number, action};
    }
};

}  // namespace sbire::coop
