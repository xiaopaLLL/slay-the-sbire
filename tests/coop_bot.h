#pragma once

#include <algorithm>
#include <optional>

#include "coop/CoopTypes.h"
#include "core/Card.h"
#include "data/CardLibrary.h"

// 仅供测试。和真实界面一样只读自己的视图，不能直接修改牌组、敌人或进度。
namespace coop_test {
using namespace sbire;
using namespace sbire::coop;

inline int vote(const View& v) {
    auto priority = [](NodeType type) {
        if (type == NodeType::Rest)
            return 3;
        if (type == NodeType::Elite)
            return 2;
        return 1;
    };
    const auto& choices = v.map.at(v.node).next;
    int best = choices.at(0);
    for (int id : choices) {
        if (priority(v.map.at(id).type) > priority(v.map.at(best).type))
            best = id;
    }
    return best;
}

inline int reward(const View& v) {
    for (const auto* name : {"quick_step", "dance_step", "flurry", "shield_bash", "forge_guard",
                             "rekindle", "bandage", "poison", "last_light", "ash_barrier",
                             "venom_blade", "ember_veil", "finisher", "poison_cloud"}) {
        const auto it = std::find(v.choices.begin(), v.choices.end(), name);
        if (it != v.choices.end())
            return static_cast<int>(it - v.choices.begin());
    }
    return -1;
}

inline Action card(const View& v) {
    int target = -1, damage = 0;
    for (int i = 0; i < static_cast<int>(v.enemies.size()); ++i) {
        const auto& e = v.enemies[i];
        if (e.hp <= 0)
            continue;
        damage += e.incoming;
        if (target < 0 || e.hp + e.block < v.enemies[target].hp + v.enemies[target].block)
            target = i;
    }
    int best = -1;
    Action result{Op::End};
    for (const auto& h : v.hand) {
        const auto c = CardLibrary::create(h.id);
        if (!c->affordable(v.me().energy))
            continue;
        int score = 1;
        if (c->type() == CardType::Attack)
            score += 30;
        if (c->hasEffect(EffectKind::Poison))
            score += 45;
        if (c->hasEffect(EffectKind::Draw))
            score += 10;
        if (c->hasEffect(EffectKind::Heal) && v.me().hp < v.me().maxHp)
            score += 24;
        if (c->hasEffect(EffectKind::Block) && damage > v.me().block + 2)
            score += 45;
        if (h.id == "shield_bash" || h.id == "flurry")
            score += 32;
        if (h.id == "ember_strike")
            score += 2;
        if (c->cost() == 0)
            score += 130;
        if (score > best) {
            best = score;
            result = {Op::Play, h.token, c->target() == TargetType::Enemy ? target : -1};
        }
    }
    return result;
}

inline std::optional<Action> next(const View& v, int role) {
    if (v.stage == Stage::Lobby) {
        if (v.me().role < 0)
            return Action{Op::Select, role};
        if (!v.me().ready)
            return Action{Op::Ready, 1};
        if (v.self == 0 && v.other().ready)
            return Action{Op::Start};
    } else if (v.stage == Stage::Battle) {
        if (v.canAct())
            return card(v);
    } else if (!v.me().ready) {
        switch (v.stage) {
            case Stage::Map:
                return Action{Op::Vote, vote(v)};
            case Stage::Loading:
                return Action{Op::Loaded};
            case Stage::Reward:
                return Action{Op::Choose, reward(v)};
            case Stage::Treasure:
                return Action{Op::Choose, 0};
            case Stage::Rest:
                return Action{Op::Choose, v.me().hp == v.me().maxHp ? 1 - v.self : v.self};
            default:
                break;
        }
    }
    return {};
}

}  // namespace coop_test
