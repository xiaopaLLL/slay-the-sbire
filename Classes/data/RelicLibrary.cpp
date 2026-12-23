// =============================================================================
// 文件：Classes/data/RelicLibrary.cpp
// 职责：遗物内容库实现。
// 说明：实现余烬灯/毒瓶/发条心脏/灰烬护符，并提供遗物工厂与获得时加成。
// 调用关系：GameSession 筛选候选，RunState 登记加成，BattleBuilder、两端界面和测试读取遗物。
// =============================================================================

#include "data/RelicLibrary.h"

#include <memory>
#include <string>
#include <utility>

#include "core/BattleState.h"
#include "core/Card.h"
#include "core/Relic.h"

namespace sbire {
namespace {

class EmberLamp final : public Relic {
public:
    std::string id() const override {
        return "ember_lamp";
    }
    std::string name() const override {
        return "余烬灯";
    }
    std::string description() const override {
        return "战斗开始时获得 5 点护盾。";
    }
    RelicTrigger trigger() const override {
        return RelicTrigger::BattleStart;
    }

    void onBattleStart(BattleState& state, BattlePlayer& owner) override {
        owner.actor.gainBlock(5);
        state.logFor(owner, "遗物「余烬灯」：获得 5 点护盾");
    }
};

class PoisonVial final : public Relic {
public:
    std::string id() const override {
        return "poison_vial";
    }
    std::string name() const override {
        return "毒瓶";
    }
    std::string description() const override {
        return "每打出一张技能牌，对目标额外施加 1 层中毒。";
    }
    RelicTrigger trigger() const override {
        return RelicTrigger::CardPlayed;
    }

    void onCardPlayed(BattleState& state, BattlePlayer& owner, const Card& card, const std::string& targetId) override {
        if (card.type() != CardType::Skill) {
            return;
        }

        // 牌效可能已击倒原目标，自身技能也可能没有传入目标。此时按列表顺序找活敌人。
        // 若调用方为自身技能传了有效的敌人 ID，毒瓶仍会优先使用它。
        Actor* target = state.findActor(targetId);
        if (target == nullptr || !state.isEnemy(*target) || !target->alive()) {
            const auto alive = state.aliveEnemies();
            target = alive.empty() ? nullptr : alive.front();
        }
        if (target == nullptr || !target->alive()) {
            return;
        }

        target->addStatus(StatusType::Poison, 1);
        state.logFor(owner, "遗物「毒瓶」：对 " + state.actorName(*target) + " 施加 1 层中毒");
    }
};

class ClockworkHeart final : public Relic {
public:
    std::string id() const override {
        return "clockwork_heart";
    }
    std::string name() const override {
        return "发条心脏";
    }
    std::string description() const override {
        return "回合结束时抽 1 张牌。";
    }
    RelicTrigger trigger() const override {
        return RelicTrigger::TurnEnd;
    }

    void onTurnEnd(BattleState& state, BattlePlayer& owner) override {
        const int drawn = owner.deck.draw(1, owner.rng);
        state.logFor(owner, "遗物「发条心脏」：抽 " + std::to_string(drawn) + " 张牌");
    }
};

class AshCharm final : public Relic {
public:
    std::string id() const override {
        return "ash_charm";
    }
    std::string name() const override {
        return "灰烬护符";
    }
    std::string description() const override {
        return "获得时：最大生命 +8。";
    }
    RelicTrigger trigger() const override {
        return RelicTrigger::Passive;
    }
};

// 灰烬舞者的初始遗物：开战获得 1 层力量，强化低费多段攻击。
class CinderBell final : public Relic {
public:
    std::string id() const override {
        return "cinder_bell";
    }
    std::string name() const override {
        return "余烬铃";
    }
    std::string description() const override {
        return "战斗开始时获得 1 层力量。";
    }
    RelicTrigger trigger() const override {
        return RelicTrigger::BattleStart;
    }

    void onBattleStart(BattleState& state, BattlePlayer& owner) override {
        owner.actor.addStatus(StatusType::Strength, 1);
        state.logFor(owner, "遗物「余烬铃」：获得 1 层力量");
    }
};

}  // namespace

// 遗物工厂：把 ID 转成具体 Relic 子类。
std::unique_ptr<Relic> createRelic(const std::string& id) {
    if (id == "ember_lamp") {
        return std::make_unique<EmberLamp>();
    }
    if (id == "poison_vial") {
        return std::make_unique<PoisonVial>();
    }
    if (id == "clockwork_heart") {
        return std::make_unique<ClockworkHeart>();
    }
    if (id == "ash_charm") {
        return std::make_unique<AshCharm>();
    }
    if (id == "cinder_bell") {
        return std::make_unique<CinderBell>();
    }
    return nullptr;
}

// 全部遗物 ID；奖励/宝箱用它过滤未拥有遗物。
std::vector<std::string> allRelicIds() {
    return {"ember_lamp", "poison_vial", "clockwork_heart", "ash_charm", "cinder_bell"};
}

bool isKnownRelic(const std::string& id) {
    for (const auto& known : allRelicIds()) {
        if (known == id) {
            return true;
        }
    }
    return false;
}

// 遗物 ID → 显示名；找不到时返回“未知遗物”。
std::string relicName(const std::string& id) {
    if (auto relic = createRelic(id)) {
        return relic->name();
    }
    return "未知遗物";
}

// 展示层只查询文案，不需要包含遗物行为接口。
std::string relicDescription(const std::string& id) {
    if (auto relic = createRelic(id))
        return relic->description();
    return {};
}

// 获得时永久加成；当前只有灰烬护符 +8 最大生命。
int relicMaxHpBonus(const std::string& id) {
    return id == "ash_charm" ? 8 : 0;
}

}  // namespace sbire
