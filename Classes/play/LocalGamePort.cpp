#include "play/LocalGamePort.h"

#include "run/GameSession.h"

namespace sbire::play {

LocalGamePort::LocalGamePort(CharacterId character, std::uint32_t seed)
    : game_(std::make_unique<GameSession>(character, seed)), view_(makeView(*game_, 0)) {
    view_.revision = 1;
}

LocalGamePort::~LocalGamePort() = default;

Receipt LocalGamePort::submit(const Input& input) {
    const auto* action = std::get_if<GameAction>(&input);
    if (!action)
        return Receipt::Rejected;
    const auto result = game_->submit(0, *action);
    updates_.message = result.reason;
    if (!result.ok)
        return Receipt::Rejected;

    // 图形版精英只有一个候选，选牌后自动领取。若发放失败，保留遗物页供重试。
    if (game_->phase() == RunPhase::RelicReward)
        updates_.message = game_->submit(0, ChooseRelic{0}).reason;
    auto next = makeView(*game_, 0);
    next.revision = view_.revision + 1;
    collectStep(view_, next, updates_.steps);
    view_ = std::move(next);
    return Receipt::Accepted;
}

PortUpdate LocalGamePort::poll() {
    PortUpdate update;
    update.message = updates_.message;
    update.steps.swap(updates_.steps);
    return update;
}

}  // namespace sbire::play
