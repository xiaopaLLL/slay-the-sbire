#include "scenes/CoopScene.h"

#include <algorithm>
#include <utility>

#include "core/Card.h"
#include "core/Relic.h"
#include "data/CardLibrary.h"
#include "data/RelicLibrary.h"
#include "ui/CardWidget.h"
#include "ui/CoopWidgets.h"

USING_NS_CC;
using namespace sbireui;
using namespace sbireui::coopui;
using sbire::NodeType;
using sbire::coop::Op;
using sbire::coop::Stage;
using std::to_string;

namespace {
std::string progressText(const sbire::coop::View& v) {
    if (v.me().ready)
        return "已锁定选择，等待队友";
    return v.other().ready ? "队友已确认，等你选择" : "双方都确认后继续";
}

Vec2 positionOf(const sbire::MapNode& node) {
    return {72.0f + node.row * 71.0f, 207.0f + node.column * 47.0f};
}

Color4B nodeColor(NodeType type) {
    switch (type) {
        case NodeType::Elite:
            return kDanger;
        case NodeType::Rest:
            return kHeal;
        case NodeType::Treasure:
            return kAccent;
        case NodeType::Boss:
            return kDanger;
        default:
            return kText;
    }
}

std::string nodeLabel(const sbire::MapNode& node) {
    if (node.type == NodeType::Start || node.type == NodeType::Boss) {
        return sbire::RunMap::nodeTypeName(node.type);
    }
    const char* type = "战";
    if (node.type == NodeType::Rest)
        type = "营";
    if (node.type == NodeType::Treasure)
        type = "宝";
    if (node.type == NodeType::Elite)
        type = "精";
    return std::string(type) + " " + to_string(node.id);
}

// 缩放父节点，避免影响 CardWidget 自身的按下和选中动画。
void rewardCard(Node* root, float x, const std::string& id, Click click) {
    auto card = sbire::CardLibrary::create(id);
    if (!card)
        return;
    auto* frame = Node::create();
    frame->setPosition(x, 354);
    frame->setScale(1.5f);
    root->addChild(frame);
    frame->addChild(CardWidget::create(*card, true, std::move(click)));
}
}  // namespace

void CoopScene::showHeader(const View& v) {
    auto* root = content_;
    panel(root, 640, 670, 1280, 100);
    panel(root, 640, 620, 1280, 2, kCardBorder);
    button(root, 88, 683, 130, "退出本局", [this] { requestLeave(); }, kMuted, 37, 17);
    line(root, 88, 642, "第 " + to_string(v.route.empty() ? 0 : v.route.size() - 1) + " 层 / 16",
         15, kMuted);
    for (int i = 0; i < sbire::coop::kSeats; ++i) {
        const auto& p = v.players[i];
        const float x = 445.0f + i * 548;
        panel(root, x - 266, 670, 1, 70, kCardBorder);
        const std::string seat = seatName(i, v.self) + "  " + p.name + " · " + roleName(p.role);
        line(root, x - 47, 697, seat, 19, i == v.self ? kAccent : kText, 368);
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

void CoopScene::showMap(const View& v) {
    auto* root = content_;
    const auto& next = v.map[v.node].next;
    const bool choose = !pending_ && !v.me().ready;
    line(root, 640, 584, "灰烬回廊  ·  投票选路", 26, kAccent);
    line(root, 640, 546, v.notice, 17, kText, 1160);
    panel(root, 640, 348, 1236, 348, Color4B(28, 24, 36, 255));
    auto* links = DrawNode::create();
    root->addChild(links);
    for (const auto& node : v.map) {
        for (int to : node.next) {
            const auto& target = v.map[to];
            const bool traveled = node.visited && target.visited;
            const bool available = node.id == v.node;
            auto color = available ? kAccent : traveled ? kBlock : kCardBorder;
            links->drawSegment(positionOf(node), positionOf(target),
                               available || traveled ? 2.5f : 1.1f, Color4F(color));
        }
    }
    auto vote = [this](int id) { return [this, id] { send({Op::Vote, id}); }; };
    for (const auto& node : v.map) {
        const auto at = positionOf(node);
        const bool active = std::find(next.begin(), next.end(), node.id) != next.end();
        const bool current = node.id == v.node;
        const bool selected = v.me().ready && v.selection == node.id;
        if (active && choose) {
            button(root, at.x, at.y, 58, nodeLabel(node), vote(node.id), kAccent, 36, 16);
            continue;
        }
        const auto border = selected       ? kHeal
                            : current      ? kAccent
                            : node.visited ? kBlock
                                           : kCardBorder;
        panel(root, at.x, at.y, 54, 32, border);
        if (!current && !selected)
            panel(root, at.x, at.y, 51, 29, kPanel);
        line(root, at.x, at.y, nodeLabel(node), 15,
             current || selected ? kBackground
             : node.visited      ? kBlock
                                 : nodeColor(node.type));
    }
    line(root, 640, 150,
         "金色为当前位置和可投路线     战 · 战斗     精 · 精英     营 · 营火     宝 · 宝箱     "
         "分票时随机采用一票",
         16, kMuted, 1180);
    for (int i = 0; i < static_cast<int>(next.size()); ++i) {
        const int id = next[i];
        float x = 640 + (i - (static_cast<int>(next.size()) - 1) * 0.5f) * 300;
        const auto& target = v.map[id];
        const bool locked = v.me().ready && id == v.selection;
        auto text = std::string(locked ? "已投  " : "投票  ") +
                    sbire::RunMap::nodeTypeName(target.type) + "  ·  节点 " + to_string(id);
        button(root, x, 90, 270, text, choose ? Click(vote(id)) : Click{});
    }
}

void CoopScene::showChoices(const View& v) {
    auto* root = content_;
    const bool reward = v.stage == Stage::Reward;
    const bool camp = v.stage == Stage::Rest;
    const auto& me = v.me();
    auto pick = [&](int index) -> Click {
        if (pending_ || me.ready)
            return {};
        return [this, index] { send({Op::Choose, index}); };
    };
    auto title = reward ? "个人奖励  ·  选择一张加入牌组"
                 : camp ? "营火  ·  选择照料对象"
                        : "公共宝箱  ·  每人选一件";
    line(root, 640, 582, title, 26, kAccent);
    line(root, 640, 541, v.notice, 17, kText, 1150);
    if (reward) {
        button(root, 1127, 580, 182, "查看战斗记录", [this] { reportPage(0); }, kBlock, 36, 17);
        line(root, 640, 506, "点击卡牌直接确认。队友会从自己的奖励中选择。", 16, kMuted);
        for (int i = 0; i < static_cast<int>(v.choices.size()); ++i) {
            const float x = 640 + (i - (static_cast<int>(v.choices.size()) - 1) * 0.5f) * 286;
            const auto& id = v.choices[i];
            rewardCard(root, x, id, pick(i));
            const bool picked = me.ready && v.selection == i;
            button(root, x, 181, 212, picked ? "已选中" : "加入牌组", pick(i));
        }
    } else if (camp) {
        line(root, 640, 500, "每人可恢复目标生命上限的 30%，向下取整。两人可照料同一人，最多回满。",
             17, kMuted);
        for (int i = 0; i < sbire::coop::kSeats; ++i) {
            float x = 389 + 502.0f * i;
            const auto& p = v.players[i];
            const int amount = std::min(p.maxHp - p.hp, std::max(1, p.maxHp * 3 / 10));
            panel(root, x, 329, 472, 280);
            portrait(root, x - 132, 358, p.role, 142);
            line(root, x + 62, 411, seatName(i, v.self) + "  " + roleName(p.role), 21, kText);
            line(root, x + 62, 357, "生命  " + health(p), 20, kText);
            line(root, x + 62, 311, "本次可恢复 " + to_string(amount) + " 点", 18, kHeal);
            const bool picked = me.ready && v.selection == i;
            button(root, x, 238, 295,
                   picked        ? "已选择"
                   : v.self == i ? "自己休息"
                                 : "照料队友",
                   pick(i), kHeal);
        }
    } else {
        line(root, 640, 498, "同时选中一件时自动猜拳，落选者获得剩余遗物。只有一件时由胜者获得。",
             17, kMuted);
        for (int i = 0; i < static_cast<int>(v.choices.size()); ++i) {
            const float x = v.choices.size() == 1 ? 640.0f : 389 + 502.0f * i;
            const auto item = sbire::createRelic(v.choices[i]);
            if (!item)
                continue;
            panel(root, x, 324, 460, 260);
            panel(root, x, 453, 460, 3, kAccent);
            line(root, x, 399, item->name(), 28, kAccent);
            paragraph(root, x, 328, 380, item->description(), 19, kText);
            button(root, x, 241, 252, me.ready && v.selection == i ? "已选中" : "选择这件遗物",
                   pick(i));
        }
    }
    if (camp || reward) {
        button(root, 640, 96, 211, me.ready && v.selection == -1 ? "已跳过" : "跳过", pick(-1),
               kMuted, 40, 17);
    }
}

void CoopScene::showResult(const View& v) {
    auto* root = content_;
    const bool victory = v.stage == Stage::Victory;
    const auto color = victory ? kAccent : kDanger;
    line(root, 640, 620, victory ? "团队通关" : "全队倒下", 43, color);
    const auto room =
        "第 " + to_string(v.route.empty() ? 0 : v.route.size() - 1) + " 层  ·  " + v.encounter;
    line(root, 640, 561, room + "     " + v.notice, 20, kText, 1130);
    for (int i = 0; i < sbire::coop::kSeats; ++i) {
        float x = 360.0f + i * 560;
        const auto& p = v.players[i];
        panel(root, x, 373, 526, 282);
        panel(root, x, 514, 526, 3, i == v.self ? kAccent : kBlock);
        line(root, x, 471, seatName(i, v.self) + "   " + p.name, 23, kText, 466);
        portrait(root, x - 134, 372, p.role, 136);
        line(root, x + 68, 409, roleName(p.role) + "  ·  " + health(p), 21, kText);
        line(root, x + 68, 361,
             "战胜 " + to_string(p.wins) + " 场    牌组 " + to_string(p.deckSize) + " 张", 18);
        if (!p.hp)
            line(root, x + 68, 314, victory ? "由队友带领通关" : "本场倒下", 16, kMuted);
        line(root, x, 268, relicList(p), 16, kBlock, 465);
    }
    std::string route;
    for (int id : v.route) {
        if (!route.empty())
            route += "   →   ";
        route += to_string(id);
    }
    line(root, 640, 187, "共同路线    " + route, 17, kMuted, 1120);
    button(root, 1127, 636, 188, "查看战斗记录", [this] { reportPage(0); }, kBlock, 40, 17);
    button(root, 640, 101, 244, "返回主菜单", [this] { returnToMenu(); });
}

void CoopScene::reportPage(int page) {
    reportPage_ = page;
    revision_ = -1;  // 下一帧切换页面，消息版本仍取自 CoopPeer。
}

void CoopScene::showReport(const View& v) {
    constexpr int pageSize = 10;
    const int count = static_cast<int>(v.log.size());
    const int pages = std::max(1, (count + pageSize - 1) / pageSize);
    const int end = std::max(0, count - reportPage_ * pageSize);
    const int first = std::max(0, end - pageSize);
    auto* root = content_;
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
