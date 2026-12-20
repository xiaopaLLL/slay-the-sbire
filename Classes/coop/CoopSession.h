#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "coop/CoopTypes.h"
#include "core/BattleEngine.h"

namespace sbire {

struct CommandResult;

namespace coop {

// 联机会话只保存房间资料和本地 BattleEngine；动作顺序由 CoopPeer 处理。
class CoopSession {
public:
    CoopSession(int seat, bool hosting, const std::string& name);

    int seat() const { return seat_; }
    bool hosting() const { return hosting_; }
    const LobbyState& lobby() const { return lobby_; }
    int lobbyRevision() const { return lobbyRevision_; }
    int battleRevision() const { return battleRevision_; }

    bool setRole(int role);
    bool setReady(bool ready);
    bool canStart() const;
    StartConfig makeStartConfig(std::uint32_t seed) const;
    bool start(const StartConfig& config);

    BattleEngine* battle() { return battle_.get(); }
    const BattleEngine* battle() const { return battle_.get(); }
    bool started() const { return battle_ != nullptr && battle_->started(); }

    bool submitAction(const Action& action, CommandResult& result);
    std::string stateHash() const;

    // 房主收到成员资料或成员收到 Lobby 快照时使用。
    void setPlayer(int seat, const std::string& name, int role, bool ready);

private:
    int seat_ = 0;
    bool hosting_ = false;
    LobbyState lobby_;
    std::unique_ptr<BattleEngine> battle_;
    int lobbyRevision_ = 1;
    int battleRevision_ = 1;
};

}  // namespace coop
}  // namespace sbire
