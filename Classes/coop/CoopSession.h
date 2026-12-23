#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>

#include "coop/CoopTypes.h"
#include "run/GameSession.h"

namespace sbire::coop {

// 房主持有，所有操作由同一线程按收到的顺序调用。无需网络或 Cocos 即可走完整章。
class CoopSession {
public:
    CoopSession(std::string hostName, int room, std::uint32_t seed);
    bool join(std::string guestName);
    void leaveLobby();
    Stage stage() const;
    int revision() const {
        return revision_;
    }
    View view(int seat) const;
    std::string previewFor(int receiver) const;
    CommandResult submit(int seat, const Command& command);

private:
    struct Request {
        Command command;
        CommandResult result;
    };

    void nextStep();
    CommandResult handle(int seat, Action action);
    CommandResult lobby(int seat, Action action);
    CommandResult hover(int seat, int token);
    std::string preview(int seat, int token) const;
    int turn() const;

    std::uint32_t seed_;
    std::unique_ptr<GameSession> game_;
    bool loading_ = false;
    int room_;
    int step_ = 1;
    int revision_ = 1;
    std::array<std::string, kSeats> names_;
    std::array<int, kSeats> roles_{{-1, -1}};
    std::array<bool, kSeats> ready_{};
    std::array<Request, kSeats> last_;
    std::array<int, kSeats> lastHover_{};
    std::array<int, kSeats> preview_{};
};

}  // namespace sbire::coop
