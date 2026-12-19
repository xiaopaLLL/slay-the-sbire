#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>

#include "coop/CoopTypes.h"
#include "core/BattleEngine.h"
#include "run/RunState.h"

namespace sbire::coop {

// 房主持有，所有操作由同一线程按收到的顺序调用。无需网络或 Cocos 即可走完整章。
class CoopSession {
public:
    CoopSession(std::string hostName, int room, std::uint32_t seed);
    bool join(std::string guestName);
    void leaveLobby();
    Stage stage() const {
        return stage_;
    }
    int revision() const {
        return revision_;
    }
    View view(int seat) const;
    CommandResult submit(int seat, const Command& command);

private:
    struct Request {
        Command command;
        CommandResult result;
    };

    void enter(Stage stage);
    CommandResult handle(int seat, Action action);
    CommandResult choose(int seat, int value);
    CommandResult enterNode();
    CommandResult play(int seat, Action action);
    CommandResult hover(int seat, int token);
    int handIndex(int seat, int token) const;
    void endBattle();
    void finishRoom();
    void awardTreasure();
    void awardCards();
    void rest();

    int room_;
    int step_ = 1;
    int revision_ = 1;
    Stage stage_ = Stage::Lobby;
    std::array<std::string, kSeats> names_;
    std::array<int, kSeats> roles_{{-1, -1}};
    std::array<bool, kSeats> ready_{};
    std::array<Request, kSeats> last_;
    std::array<int, kSeats> lastHover_{};
    std::array<int, kSeats> preview_{};
    std::array<std::optional<int>, kSeats> selected_;

    RunMap map_;
    std::vector<int> route_;
    std::array<RunState, kSeats> runs_;
    Rng encounters_;
    Rng draws_;
    std::array<Rng, kSeats> rewards_;
    std::unique_ptr<BattleEngine> battle_;
    std::string encounter_;
    std::string notice_;
    std::array<std::vector<std::string>, kSeats> choices_;
    std::string playedCard_;
    int actor_ = -1;
    int target_ = -1;
};

}  // namespace sbire::coop
