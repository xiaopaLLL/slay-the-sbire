#include "scenes/RoomPages.h"
#include "scenes/MapPage.h"

#include <algorithm>
#include <utility>

#include "data/CardLibrary.h"
#include "data/RelicLibrary.h"
#include "ui/CardWidget.h"
#include "ui/GameWidgets.h"

USING_NS_CC;
using namespace sbireui;
using namespace sbireui::widgets;
using sbire::NodeType;
using sbire::play::Stage;
using std::to_string;

namespace {
std::string progressText(const sbire::play::GameView& v) {
    if (!v.team())
        return {};
    if (v.me().ready)
        return "已锁定选择，等待队友";
    return v.other().ready ? "队友已确认，等你选择" : "双方都确认后继续";
}

// 缩放父节点，避免影响 CardWidget 自身的按下和选中动画。
void rewardCard(Node* root, float x, const std::string& id, Click click) {
    auto card = sbire::CardLibrary::info(id);
    if (!card)
        return;
    auto* frame = Node::create();
    frame->setPosition(x, 354);
    frame->setScale(1.5f);
    root->addChild(frame);
    frame->addChild(CardWidget::create(*card, true, std::move(click)));
}
}  // namespace

void RoomPages::render(const View& v, bool pending, const std::string& message, int report,
                       bool summary) {
    pending_ = pending;
    locked_ = pending || v.me().ready;
    reportPage_ = report;
    if (report >= 0)
        return showReport(v);
    if (sbire::play::terminal(v.stage))
        return showResult(v);
    showHeader(v, message);
    if (summary) {
        panel(this, 640, 340, 760, 290, Color4B(24, 18, 40, 224));
        panel(this, 640, 485, 760, 3, kAccent);
        line(this, 640, 428, "战后奖励", 34, kAccent);
        line(this, 640, 342, v.notice, 24, kText, 700);
        button(this, 640, 235, 254, "继续前进", proceed);
        return;
    }
    switch (v.stage) {
        case Stage::Map:
            showMap(v);
            break;
        case Stage::Rest:
            showRest(v);
            break;
        case Stage::Reward:
            showReward(v);
            break;
        case Stage::Treasure:
        case Stage::RelicReward:
            showTreasure(v);
            break;
        default:
            break;
    }
}

RoomPages::Click RoomPages::choose(sbire::GameAction action) {
    if (locked_)
        return {};
    return [this, action] { submit(action); };
}

void RoomPages::showHeader(const View& v, const std::string& message_) {
    auto* root = this;
    panel(root, 640, 670, 1280, 100);
    panel(root, 640, 620, 1280, 2, kCardBorder);
    button(root, 88, 683, 130, "退出本局", [this] { requestLeave(); }, kMuted, 37, 17);
    line(root, 88, 642, "第 " + to_string(v.route.empty() ? 0 : v.route.size() - 1) + " 层 / 16",
         15, kMuted);
    for (int i = 0; i < v.playerCount; ++i) {
        const auto& p = v.players[i];
        const float x = v.team() ? 445.0f + i * 548 : 716.0f;
        panel(root, x - 266, 670, 1, 70, kCardBorder);
        const std::string seat =
            v.team() ? seatName(i, v.self) + "  " + p.name + " · " + roleName(p.role)
                     : roleName(p.role);
        line(root, x - 47, 697, seat, 19, i == v.self ? kAccent : kText, 368);
        if (v.team())
            line(root, x + 185, 697, p.ready ? "已确认" : "选择中", 16, p.ready ? kHeal : kMuted);
        line(root, x, 669,
             "生命 " + health(p) + "      牌组 " + to_string(p.deckSize) + "      胜场 " +
                 to_string(p.wins),
             17, kText);
        line(root, x, 642, "遗物  " + relicList(p), 15, kBlock, 512);
    }
    const auto status = pending_ ? "等待房主确认" : message_.empty() ? progressText(v) : message_;
    line(root, 640, 34, status, 17, message_.empty() ? kMuted : kDanger, 1150);
}

void RoomPages::showMap(const View& v) {
    auto* root = this;
    const auto& next = v.available;
    const bool enabled = !locked_;
    auto* page = MapPage::create();
    page->render(v, enabled, [this](int id) { submit(sbire::ChooseNode{id}); });
    addChild(page, -1);
    line(root, 640, 584, v.team() ? "杀避尖塔  ·  投票选路" : "杀避尖塔", 28, kAccent);
    line(root, 640, 546, v.notice, 17, kText, 1160);
    line(root, 640, 124,
         v.team() ? "滚轮浏览地图，点击高亮节点投票" : "滚轮浏览地图，点击高亮节点前进", 15,
         kMuted);
    for (int i = 0; i < static_cast<int>(next.size()); ++i) {
        const int id = next[i];
        float x = 640 + (i - (static_cast<int>(next.size()) - 1) * 0.5f) * 300;
        const auto& target = v.map[id];
        const bool locked = v.me().ready && id == v.selection;
        auto text = std::string(!v.team() ? "前往  "
                                : locked  ? "已投  "
                                          : "投票  ") +
                    sbire::RunMap::nodeTypeName(target.type) + "  ·  节点 " + to_string(id);
        button(root, x, 78, 270, text, choose(sbire::ChooseNode{id}));
    }
}

void RoomPages::showReward(const View& v) {
    line(this, 640, 582, "选择一张卡牌加入牌组", 27, kAccent);
    line(this, 640, 541, v.notice, 17, kText, 1150);
    button(this, 1127, 580, 168, "查看日志", [this] { reportPage(0); }, kBlock, 36, 17);
    for (int i = 0; i < static_cast<int>(v.choices.size()); ++i) {
        const float x = 640 + (i - (static_cast<int>(v.choices.size()) - 1) * 0.5f) * 286;
        auto pick = choose(sbire::ChooseCard{i});
        rewardCard(this, x, v.choices[i], pick);
        button(this, x, 181, 212, v.selection == i ? "已选中" : "加入牌组", pick);
    }
    button(this, 640, 96, 211, v.me().ready && v.selection == -1 ? "已跳过" : "跳过",
           choose(sbire::SkipCard{}), kMuted, 40, 17);
}

void RoomPages::showRest(const View& v) {
    line(this, 640, 582, "休息处", 28, kAccent);
    line(this, 640, 541, v.notice, 17, kText, 1150);
    for (int i = 0; i < v.playerCount; ++i) {
        const float x = v.team() ? 389 + 502.0f * i : 640.0f;
        const auto& p = v.players[i];
        panel(this, x, 329, 472, 280);
        portrait(this, x - 132, 358, p.role, 152);
        line(this, x + 62, 411, (v.team() ? seatName(i, v.self) + "  " : "") + roleName(p.role),
             21, kAccent);
        line(this, x + 62, 357, "生命  " + health(p), 20);
        line(this, x + 62, 311, "可恢复 " + to_string(p.healAmount) + " 点生命", 18, kHeal);
        button(this, x, 238, 295,
               v.selection == i ? "已选择"
               : v.self == i    ? "休息"
                                : "照料队友",
               choose(sbire::Rest{i}), kHeal);
    }
    button(this, 640, 96, 211, v.me().ready && v.selection == -1 ? "已跳过" : "跳过",
           choose(sbire::LeaveRoom{}), kMuted, 40, 17);
}

void RoomPages::showTreasure(const View& v) {
    line(this, 640, 582, v.team() ? "宝箱  ·  每人选一件" : "宝箱", 28, kAccent);
    line(this, 640, 541, v.notice, 17, kText, 1150);
    if (v.choices.empty())
        line(this, 640, 350, "宝箱已空。", 22, kText);
    for (int i = 0; i < static_cast<int>(v.choices.size()); ++i) {
        const float x = v.choices.size() == 1 ? 640.0f : 389 + 502.0f * i;
        const auto& id = v.choices[i];
        if (!sbire::isKnownRelic(id))
            continue;
        panel(this, x, 324, 460, 260);
        panel(this, x, 453, 460, 3, kAccent);
        line(this, x, 399, sbire::relicName(id), 28, kAccent);
        paragraph(this, x, 328, 380, sbire::relicDescription(id), 19, kText);
        button(this, x, 241, 252, v.selection == i ? "已选择" : "领取遗物",
               choose(sbire::ChooseRelic{i}));
    }
    if (!v.team() && v.stage == Stage::Treasure)
        button(this, 640, 96, 211, "离开", choose(sbire::LeaveRoom{}), kMuted, 40, 17);
}

void RoomPages::showResult(const View& v) {
    auto* root = this;
    const bool victory = v.stage == Stage::Victory;
    const auto color = victory ? kAccent : kDanger;
    line(root, 640, 622,
         v.team() ? (victory ? "双人通关" : "全队阵亡") : (victory ? "通 关" : "败 北"), 48,
         color);
    const auto room =
        "第 " + to_string(v.route.empty() ? 0 : v.route.size() - 1) + " 层  ·  " + v.encounter;
    line(root, 640, 561, room + "     " + v.notice, 20, kText, 1130);
    for (int i = 0; i < v.playerCount; ++i) {
        float x = v.team() ? 360.0f + i * 560 : 640.0f;
        const auto& p = v.players[i];
        panel(root, x, 373, 526, 282);
        panel(root, x, 514, 526, 3, i == v.self ? kAccent : kBlock);
        line(root, x, 471, v.team() ? seatName(i, v.self) + "   " + p.name : "个人战果", 23, kText,
             466);
        portrait(root, x - 134, 372, p.role, 136);
        line(root, x + 68, 409, roleName(p.role) + "  ·  " + health(p), 21, kText);
        line(root, x + 68, 361,
             "战胜 " + to_string(p.wins) + " 场    牌组 " + to_string(p.deckSize) + " 张", 18);
        if (!v.team())
            line(root, x + 68, 314, "本局新增 " + to_string(p.cardsAdded) + " 张牌", 16, kMuted);
        else if (!p.hp)
            line(root, x + 68, 314, victory ? "由队友带领通关" : "本场倒下", 16, kMuted);
        line(root, x, 268, relicList(p), 16, kBlock, 465);
    }
    std::string route;
    for (int id : v.route) {
        if (!route.empty())
            route += "  ->  ";
        route += to_string(id);
    }
    line(root, 640, 187, (v.team() ? "共同路线    " : "路线    ") + route, 17, kMuted, 1120);
    button(root, 1127, 636, 168, "查看日志", [this] { reportPage(0); }, kBlock, 40, 17);
    button(root, v.team() ? 640.0f : 790.0f, 101, 244, "返回主页", returnToMenu);
    if (!v.team())
        button(root, 490, 101, 244, "再来一局", restart);
}

void RoomPages::showReport(const View& v) {
    constexpr int pageSize = 10;
    const int count = static_cast<int>(v.log.size());
    const int pages = std::max(1, (count + pageSize - 1) / pageSize);
    const int end = std::max(0, count - reportPage_ * pageSize);
    const int first = std::max(0, end - pageSize);
    auto* root = this;
    line(root, 640, 642, "战斗记录  ·  " + v.encounter, 29, kAccent, 1120);
    line(root, 640, 586, v.notice, 19, kText, 1120);
    for (int i = first; i < end; ++i) {
        const float y = 531 - 39.0f * (i - first);
        panel(root, 640, y, 934, 37, i % 2 == 0 ? kPanel : kPanelLight);
        line(root, 640, y, v.log[i], 17, kText, 894);
    }
    line(root, 640, 129,
         "最近 " + to_string(count) + " 条记录     " + to_string(pages - reportPage_) + " / " +
             to_string(pages),
         16, kMuted);
    button(root, 380, 71, 188, "更早",
           first > 0 ? Click([this] { reportPage(reportPage_ + 1); }) : Click{}, kBlock);
    button(root, 640, 71, 230, v.stage == Stage::Reward ? "返回奖励" : "返回战果",
           [this] { reportPage(-1); });
    button(root, 900, 71, 188, "较新",
           reportPage_ > 0 ? Click([this] { reportPage(reportPage_ - 1); }) : Click{}, kBlock);
}
