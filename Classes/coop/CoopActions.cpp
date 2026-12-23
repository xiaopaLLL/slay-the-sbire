#include "coop/CoopActions.h"

#include "core/BattleEngine.h"
#include "run/GameSession.h"

namespace sbire::coop {

std::optional<Action> encodeAction(const play::Input& input, const play::GameView& view) {
    if (const auto* hover = std::get_if<play::Preview>(&input))
        return Action{Op::Hover, hover->token};
    if (std::holds_alternative<play::Loaded>(input))
        return Action{Op::Loaded};
    const auto* action = std::get_if<GameAction>(&input);
    if (!action)
        return std::nullopt;

    if (const auto* node = std::get_if<ChooseNode>(action))
        return Action{Op::Vote, node->node};
    if (const auto* card = std::get_if<PlayCard>(action)) {
        if (card->targetId.empty())
            return Action{Op::Play, card->token};
        for (int i = 0; i < static_cast<int>(view.enemies.size()); ++i)
            if (card->targetId == view.enemies[i].instanceId)
                return Action{Op::Play, card->token, i};
        return std::nullopt;
    }
    if (std::holds_alternative<EndTurn>(*action))
        return Action{Op::End};
    if (std::holds_alternative<ResumeTurn>(*action))
        return Action{Op::Resume};

    // 选择共用一个操作码，严格区分负数和显式跳过，避免把无效编号翻译为跳过。
    if (view.stage == Stage::Rest) {
        if (std::holds_alternative<LeaveRoom>(*action))
            return Action{Op::Choose, -1};
        if (const auto* rest = std::get_if<Rest>(action); rest && rest->target >= 0)
            return Action{Op::Choose, rest->target};
    } else if (view.stage == Stage::Reward) {
        if (std::holds_alternative<SkipCard>(*action))
            return Action{Op::Choose, -1};
        if (const auto* card = std::get_if<ChooseCard>(action); card && card->index >= 0)
            return Action{Op::Choose, card->index};
    } else if (view.stage == Stage::Treasure) {
        if (const auto* relic = std::get_if<ChooseRelic>(action); relic && relic->index >= 0)
            return Action{Op::Choose, relic->index};
    }
    return std::nullopt;
}

// 将线上操作码翻译为明确的游戏意图。索引仅在通过场次和轮次检查后转换。
std::optional<GameAction> decodeAction(const GameSession& game, Action action) {
    const int value = action.value;
    switch (action.op) {
        case Op::Vote:
            return ChooseNode{value};
        case Op::End:
            return EndTurn{};
        case Op::Resume:
            return ResumeTurn{};
        case Op::Play: {
            if (game.phase() != RunPhase::Battle)
                return std::nullopt;
            const auto& enemies = game.battle().state().enemies();
            if (action.target < -1 || action.target >= static_cast<int>(enemies.size()))
                return std::nullopt;
            return PlayCard{value, action.target == -1 ? "" : enemies[action.target]->id()};
        }
        case Op::Choose:
            if (game.phase() == RunPhase::Rest) {
                if (value == -1)
                    return LeaveRoom{};
                return Rest{value};
            }
            if (game.phase() == RunPhase::Reward) {
                if (value == -1)
                    return SkipCard{};
                return ChooseCard{value};
            }
            if (game.phase() == RunPhase::Treasure)
                return ChooseRelic{value};
            break;
        default:
            break;
    }
    return std::nullopt;
}

}  // namespace sbire::coop
