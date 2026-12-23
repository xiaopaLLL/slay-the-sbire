#include "play/BattleStep.h"

#include <utility>

namespace sbire::play {

void collectStep(const GameView& before, const GameView& after, std::vector<BattleStep>& steps) {
    if (before.stage != Stage::Battle || before.node != after.node ||
        after.revision <= before.revision)
        return;

    const BoardView& board =
        after.finalBoard ? *after.finalBoard : static_cast<const BoardView&>(after);
    BattleStep step{after.revision, after.node, before.turn, after.stage, board, after.events, {}};
    if (after.log.size() > before.log.size())
        step.newLogLines.assign(after.log.begin() + before.log.size(), after.log.end());
    steps.push_back(std::move(step));
}

void BattlePlayback::start(const GameView& initial) {
    waiting_.clear();
    displayed_ = initial;
}

bool BattlePlayback::push(BattleStep step) {
    const int last = waiting_.empty() ? displayed_.revision : waiting_.back().seq;
    if (step.node != displayed_.node || step.seq <= last)
        return false;
    // 同一次轮询可能既解除载入屏障，又收到首张牌。先把开场棋盘切到正确回合，
    // 不提前套用第一张牌的伤害，也不让“载入中”阻塞本人的操作。
    if (displayed_.stage == Stage::Loading) {
        displayed_.stage = Stage::Battle;
        displayed_.turn = step.turnBefore;
        for (auto& p : displayed_.players) p.ready = false;
    }
    waiting_.push_back(std::move(step));
    return true;
}

void BattlePlayback::advance() {
    if (waiting_.empty())
        return;
    auto& step = waiting_.front();
    static_cast<BoardView&>(displayed_) = std::move(step.viewAfter);
    displayed_.revision = step.seq;
    displayed_.stage = step.stage;
    displayed_.log.insert(displayed_.log.end(), step.newLogLines.begin(), step.newLogLines.end());
    waiting_.pop_front();
}

}  // namespace sbire::play
