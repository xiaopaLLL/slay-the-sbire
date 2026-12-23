#include "coop/CoopSession.h"

#include <utility>

#include "coop/CoopActions.h"
#include "core/BattleEngine.h"
#include "data/CharacterLibrary.h"

namespace sbire::coop {
namespace {

bool sameRequest(const Command& a, const Command& b) {
    return a.room == b.room && a.step == b.step && a.turn == b.turn && a.number == b.number &&
           a.action.op == b.action.op && a.action.value == b.action.value &&
           a.action.target == b.action.target;
}

}  // namespace

CoopSession::CoopSession(std::string hostName, int room, std::uint32_t seed)
    : seed_(seed), room_(room) {
    names_[0] = std::move(hostName);
}

Stage CoopSession::stage() const {
    if (!game_)
        return Stage::Lobby;
    return loading_ ? Stage::Loading : play::stageOf(game_->phase());
}

int CoopSession::turn() const {
    return stage() == Stage::Battle ? game_->battle().state().turn() : 0;
}

bool CoopSession::join(std::string guestName) {
    if (stage() != Stage::Lobby || !names_[1].empty() || guestName.empty())
        return false;
    names_[1] = std::move(guestName);
    ++revision_;
    return true;
}

void CoopSession::leaveLobby() {
    if (stage() != Stage::Lobby)
        return;
    names_[1].clear();
    roles_[1] = -1;
    last_[1] = {};
    lastHover_[1] = 0;
    nextStep();
    ++revision_;
}

void CoopSession::nextStep() {
    ++step_;
    ready_ = {};
    preview_ = {};
}

CommandResult CoopSession::submit(int seat, const Command& cmd) {
    if (seat < 0 || seat >= kSeats || names_[seat].empty() || cmd.room != room_ ||
        cmd.number <= 0) {
        return CommandResult::fail("房间或玩家无效");
    }
    const bool preview = cmd.action.op == Op::Hover;
    auto& last = last_[seat];
    // 同时只允许本人一个未确认动作。旧号不能重放，同号换牌也不能通过。
    if (!preview && cmd.number <= last.command.number) {
        if (sameRequest(last.command, cmd))
            return last.result;
        return CommandResult::fail("重复或过期的操作");
    }
    if (cmd.step != step_ || cmd.turn != turn() || terminal(stage())) {
        return CommandResult::fail("该步骤或回合已经结束");
    }
    if (preview) {
        if (cmd.number <= lastHover_[seat])
            return CommandResult::fail("过期的预览");
        lastHover_[seat] = cmd.number;
        return hover(seat, cmd.action.value);
    }

    const auto result = handle(seat, cmd.action);
    last = {cmd, result};
    if (result.ok)
        ++revision_;
    return result;
}

CommandResult CoopSession::lobby(int seat, Action action) {
    const int value = action.value;
    if (action.op == Op::Select && isKnownCharacter(static_cast<CharacterId>(value))) {
        roles_[seat] = value;
        ready_[seat] = false;
    } else if (action.op == Op::Ready && (value == 0 || value == 1)) {
        if (roles_[seat] < 0)
            return CommandResult::fail("请先选角色");
        ready_[seat] = value == 1;
    } else if (action.op == Op::Start && seat == 0) {
        if (!ready_[0] || !ready_[1])
            return CommandResult::fail("等待双方准备");
        game_ = std::make_unique<GameSession>(static_cast<CharacterId>(roles_[0]),
                                              static_cast<CharacterId>(roles_[1]), seed_);
        nextStep();
    } else {
        return CommandResult::fail("此时不能执行这个操作");
    }
    return CommandResult::success();
}

CommandResult CoopSession::handle(int seat, Action action) {
    if (!game_)
        return lobby(seat, action);
    if (loading_) {
        if (action.op != Op::Loaded || ready_[seat])
            return CommandResult::fail("等待双方载入战斗");
        ready_[seat] = true;
        if (ready_[0] && ready_[1]) {
            loading_ = false;
            nextStep();
        }
        return CommandResult::success();
    }

    const auto request = decodeAction(*game_, action);
    if (!request)
        return CommandResult::fail("此时不能执行这个操作");
    const auto before = game_->phase();
    const int node = game_->map().currentNode();
    const int previousTurn = turn();
    auto result = game_->submit(seat, *request);
    if (!result.ok)
        return result;

    if (before != game_->phase()) {
        loading_ = game_->phase() == RunPhase::Battle;
        nextStep();
    } else if (node != game_->map().currentNode()) {
        // 空宝箱直接返回地图，仍要让旧地图的投票过期，并保留原有两次步骤变更。
        ++step_;
        nextStep();
    } else if (previousTurn != turn()) {
        preview_ = {};
    } else if (action.op == Op::Play && preview_[seat] == action.value) {
        preview_[seat] = 0;
    }
    return result;
}

std::string CoopSession::preview(int seat, int token) const {
    if (stage() != Stage::Battle || token <= 0)
        return {};
    const auto& player = game_->battle().state().participant(seat);
    const int index = player.deck.handIndex(seat, token);
    if (!player.actor.alive() || index < 0)
        return {};
    return player.deck.hand()[index]->id();
}

CommandResult CoopSession::hover(int seat, int token) {
    if (stage() != Stage::Battle)
        return CommandResult::fail("不在战斗中");
    if (token != -1 && preview(seat, token).empty())
        return CommandResult::fail("预览牌已失效");
    preview_[seat] = token;
    return CommandResult::success();
}

std::string CoopSession::previewFor(int receiver) const {
    if (receiver < 0 || receiver >= kSeats)
        return {};
    const int sender = 1 - receiver;
    return preview(sender, preview_[sender]);
}

View CoopSession::view(int seat) const {
    View v;
    if (game_)
        static_cast<play::GameView&>(v) = play::makeView(*game_, seat);
    v.room = room_;
    v.step = step_;
    v.revision = revision_;
    v.self = seat;
    v.stage = stage();
    v.turn = turn();
    if (loading_)
        for (auto& card : v.hand) card.playable = false;
    for (int i = 0; i < kSeats; ++i) {
        v.players[i].name = names_[i];
        if (v.finalBoard)
            v.finalBoard->players[i].name = names_[i];
        if (!game_)
            v.players[i].role = roles_[i];
        if (!game_ || loading_)
            v.players[i].ready = ready_[i];
    }
    v.preview = previewFor(seat);
    return v;
}

}  // namespace sbire::coop
