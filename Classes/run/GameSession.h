#pragma once

#include <memory>

#include "run/Encounter.h"
#include "run/GameAction.h"
#include "run/RoomRules.h"

namespace sbire {

class BattleEngine;

enum class RelicOffer { Single, ChooseFromTwo };

// 三个入口共用的整局流程。每局只有一张地图、一处当前房间和一场正在进行的战斗。
class GameSession {
public:
    GameSession(CharacterId character, std::uint32_t seed, RelicOffer offer = RelicOffer::Single);
    GameSession(CharacterId first, CharacterId second, std::uint32_t seed);
    GameSession(const GameSession&) = delete;
    GameSession& operator=(const GameSession&) = delete;
    ~GameSession();

    void startNewRun(CharacterId character, std::uint32_t seed = 0);

    RunPhase phase() const;
    int playerCount() const {
        return static_cast<int>(party_.size());
    }
    const RunState& run(int seat = 0) const {
        return party_.at(seat);
    }
    const RunMap& map() const {
        return map_;
    }
    const Encounter& encounter() const {
        return encounter_;
    }
    NodeType currentNodeType() const;
    bool bossDefeated() const {
        return phase() == RunPhase::Victory;
    }
    const std::string& notice() const {
        return notice_;
    }
    const std::vector<BattleEvent>& events() const {
        return events_;
    }
    std::optional<int> selection(int seat) const;
    const ItemIds& cardRewards(int seat = 0) const;
    const ItemIds& relicRewards() const;
    int restHealAmount(int seat = 0) const;

    CommandResult submit(int seat, const GameAction& action);

    // 单机入口的便捷调用，同样经过阶段、席位与候选校验。
    bool enterNode(int nodeId) {
        return submit(0, ChooseNode{nodeId}).ok;
    }
    bool claimCard(const std::string& id);
    bool skipCardReward() {
        return submit(0, SkipCard{}).ok;
    }
    bool claimRelic(const std::string& id);
    bool rest() {
        return submit(0, Rest{0}).ok;
    }
    bool leaveRoom() {
        return submit(0, LeaveRoom{}).ok;
    }

    // 上一场引擎保留到下一次进房，以便读取结算日志和转场。
    bool hasBattle() const;
    const BattleEngine& battle() const;

private:
    friend struct GameSessionTestAccess;
    BattleEngine& activeBattle();
    bool settleBattle();
    bool cooperative() const {
        return playerCount() == 2;
    }
    std::size_t relicLimit() const {
        return offer_ == RelicOffer::Single ? 1 : 2;
    }
    CommandResult submitRoom(int seat, const GameAction& action);
    CommandResult choose(int seat, Picks& picks, int value);
    CommandResult enterVotedNode(const Picks& votes);
    CommandResult fight(int seat, const GameAction& action);
    CommandResult afterStep(CommandResult result);

    rooms::Party party_;
    RunMap map_;
    RoomState room_;
    RelicOffer offer_;
    // 单机的奖励也使用 encounters_。双人按用途、席位独立取随机数。
    Rng encounters_;
    Rng draws_;
    rooms::RewardRngs rewards_;
    std::unique_ptr<const BattleEngine> lastBattle_;
    Encounter encounter_;
    std::string notice_;
    std::vector<BattleEvent> events_;
};

}  // namespace sbire
