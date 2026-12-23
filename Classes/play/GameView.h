#pragma once

#include <optional>

#include "core/BattleTypes.h"
#include "run/RoomState.h"
#include "run/RunMap.h"

namespace sbire {
class GameSession;
namespace play {

enum class Stage {
    Lobby,
    Map,
    Loading,
    Battle,
    Reward,
    Treasure,
    Rest,
    Victory,
    Defeat,
    RelicReward
};

inline bool terminal(Stage stage) {
    return stage == Stage::Victory || stage == Stage::Defeat;
}

struct PlayerView {
    std::string name;
    std::string instanceId;
    int role = -1;
    bool ready = false;  // 已准备、已载入或已完成本房间选择
    bool ended = false;
    int cardsAdded = 0;
    int healAmount = 0;  // 进入营火时，一次照料的实际恢复量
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
    std::string instanceId;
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
    int token = 0;          // 只供本人使用。本场唯一，离手即失效。
    bool playable = false;  // 当前可选，具体目标仍在受理时校验。
};

// 画面随每一步推进的部分。手牌和操作状态始终从最新 GameView 读取。
struct BoardView {
    int turn = 0;
    std::array<PlayerView, kMaxPlayers> players;
    std::vector<EnemyView> enemies;
};

// 只含指定接收者允许看到的数据。不传种子、牌堆顺序、队友手牌和私人奖励。
struct GameView : BoardView {
    int self = 0;
    int playerCount = 2;
    int revision = 0;
    Stage stage = Stage::Lobby;
    int node = -1;
    int selection = -1;
    std::vector<MapNode> map;
    std::vector<int> available;
    int columns = 0;
    std::vector<int> route;
    // 仅本人在地图或战斗中可查看的整局牌组，和本场洗牌顺序无关。
    std::vector<std::string> ownDeck;
    std::vector<HandCard> hand;
    std::vector<std::string> choices;
    std::vector<std::string> log;  // 端口内保留本场完整记录，网络只传新增行。
    std::string encounter;
    std::string notice;   // 上一次分配、治疗、投票或救援结果
    std::string preview;  // 对方正在展示的公开卡牌模板
    bool boss = false;
    std::vector<BattleEvent> events;
    // 仅在战斗切到奖励或战果的那次更新中提供。此时 players 已是战后进度。
    std::optional<BoardView> finalBoard;

    bool team() const {
        return playerCount > 1;
    }

    const PlayerView& me() const {
        return players[self];
    }
    const PlayerView& other() const {
        return players[1 - self];
    }
    bool canAct() const {
        return stage == Stage::Battle && me().hp > 0 && !me().ended;
    }
};

Stage stageOf(RunPhase phase);
GameView makeView(const GameSession& session, int seat);

}  // namespace play
}  // namespace sbire
