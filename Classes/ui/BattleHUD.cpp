#include "ui/BattleHUD.h"

#include <algorithm>
#include "ui/GameWidgets.h"

namespace sbireui {
using namespace cocos2d;
using namespace widgets;
using sbire::play::Stage;
using std::to_string;

void BattleHUD::refresh(const sbire::play::GameView& view_, const sbire::play::GameView& latest) {
    this->removeAllChildren();
    panel(this, 640, 672, 1280, 96);
    panel(this, 640, 624, 1280, 2, kCardBorder);
    panel(this, 640, 227, 1280, 2, kCardBorder);
    button(this, 117, 690, 169, "退出本局", [this] { leave(); }, kMuted, 34, 16);
    const auto turn =
        view_.stage == Stage::Loading ? "载入中" : "第 " + to_string(view_.turn) + " 轮";
    line(this, 117, 649, view_.encounter + "  ·  " + turn, 17, kAccent, 218);
    for (int i = 0; i < view_.playerCount; ++i) {
        float x = view_.team() ? 494 + 524.0f * i : 750.0f;
        panel(this, x - 258, 673, 1, 66, kCardBorder);
        const auto& p = view_.players[i];
        // 生命和护盾跟随演出。自己的手牌、能量和结束意愿与可操作状态同步。
        const auto& input =
            i == view_.self && latest.stage == Stage::Battle && latest.turn == view_.turn
                ? latest.me()
                : p;
        std::string state = input.ended ? "已结束" : "行动中";
        if (p.hp <= 0)
            state = "已倒下 · 旁观";
        if (view_.stage == Stage::Loading)
            state = p.ready ? "已就绪" : "载入中";
        line(this, x, 696,
             (view_.team() ? seatName(i, view_.self) + "  " + p.name + " · " : "") +
                 roleName(p.role) + "     生命 " + health(p) + "     " + state,
             18, i == view_.self ? kAccent : kText, 482);
        line(this, x, 670,
             "盾 " + to_string(p.block) + "   毒 " + to_string(p.poison) + "   力 " +
                 to_string(p.strength) + "      能量 " + to_string(input.energy) + "   手牌 " +
                 to_string(input.handSize) + "   已出 " + to_string(p.played),
             16, kText, 482);
        line(this, x, 643, relicList(p), 14, kBlock, 480);
    }
}

}  // namespace sbireui
