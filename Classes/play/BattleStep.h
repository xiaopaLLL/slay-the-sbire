#pragma once

#include <deque>
#include "play/GameView.h"

namespace sbire::play {

// 一次已确认的战斗操作。seq 复用整局的 revision，房间变化可以跳号。
// 每步仅保存棋盘、公开事件和新增日志，不复制地图、奖励、手牌或整场历史。
struct BattleStep {
    int seq = 0;
    int node = -1;
    int turnBefore = 0;
    Stage stage = Stage::Battle;
    BoardView viewAfter;
    std::vector<BattleEvent> events;
    std::vector<std::string> newLogLines;

    // 本步最多打出一张牌。身份、实际目标和牌种只在事件中保存一份。
    const BattleEvent* card() const {
        return !events.empty() && events.front().kind == BattleEventKind::Card ? &events.front()
                                                                               : nullptr;
    }
};

// 一次提交只产生一个已确认步骤。进入战斗、拒绝、悬停、重复回执都不入队。
void collectStep(const GameView& before, const GameView& after, std::vector<BattleStep>& steps);

// 每场战斗对应一个播放队列。只有画面会调用 advance()，端口的最新状态不受影响。
class BattlePlayback {
public:
    void start(const GameView& initial);
    bool push(BattleStep step);
    void advance();
    const GameView& displayed() const {
        return displayed_;
    }
    const std::deque<BattleStep>& waiting() const {
        return waiting_;
    }

private:
    GameView displayed_;
    std::deque<BattleStep> waiting_;
};

}  // namespace sbire::play
