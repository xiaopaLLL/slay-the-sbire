// =============================================================================
// 文件：Classes/core/Effect.cpp
// 职责：具体卡牌效果实现。
// 说明：伤害、护盾、中毒、治疗、引爆、抽牌各自实现 apply()，并写入战斗日志。
// 调用关系：由 Card::play 逐个调用；通过 BattleState 找到 Actor 并修改数值。
// =============================================================================

#include "core/Effect.h"

#include <algorithm>
#include <string>

#include "core/Actor.h"
#include "core/BattleState.h"
#include "core/Deck.h"

namespace sbire {

// 伤害效果：目标 id → Actor；伤害先扣护盾，日志记录实际扣血/护盾吸收。
void DamageEffect::apply(BattleState& state, const std::string& sourceId,
                         const std::string& targetId) const {
    //所有实例人物都继承自Actor类，所以这里可以直接用Actor*指针来接收返回值
    Actor* target = state.findActor(targetId);//从保存战斗状态的state中找到目标id对应的Actor对象，返回指针，state初始化在battleengine的start()里
    if (target == nullptr || !target->alive()) {
        return;
    }

    int amount = amount_;
    if (const Actor* source = state.findActor(sourceId)) {
        amount += source->status(StatusType::Strength);
    }

    const int blockBefore = target->block();
    const int dealt = target->takeDamage(amount);// takeDamage会先扣护盾，再扣血，返回实际扣血量
    const int blocked = blockBefore - target->block();//计算护盾吸收量，blockBefore是扣血前的护盾值，target->block()是扣血后的护盾值，两者相减就是吸收的护盾量

    std::string line =
        "对 " + state.actorName(*target) + " 造成 " + std::to_string(dealt) + " 点伤害";
    if (blocked > 0) {
        line += "（护盾吸收 " + std::to_string(blocked) + "）";
    }
    if (!target->alive()) {
        line += "，" + state.actorName(*target) + " 倒下";
    }
    state.addLog(line);
}

std::string DamageEffect::describe() const {
    return "造成 " + std::to_string(amount_) + " 点伤害";
}

// 护盾效果：作用于出牌者（sourceId），不关心目标。
void BlockEffect::apply(BattleState& state, const std::string& sourceId,
                        const std::string& /*targetId*/) const {
    if (Actor* source = state.findActor(sourceId)) {
        source->gainBlock(amount_);
        state.addLog(state.actorName(*source) + " 获得 " + std::to_string(amount_) + " 点护盾");
    }
}

std::string BlockEffect::describe() const {
    return "获得 " + std::to_string(amount_) + " 点护盾";
}

// 中毒效果：给目标叠加层数；不立即扣血。
void PoisonEffect::apply(BattleState& state, const std::string& /*sourceId*/,
                         const std::string& targetId) const {
    if (Actor* target = state.findActor(targetId)) {
        target->addStatus(StatusType::Poison, stacks_);
        state.addLog(state.actorName(*target) + " 获得 " + std::to_string(stacks_) + " 层中毒");
    }
}

std::string PoisonEffect::describe() const {
    return "施加 " + std::to_string(stacks_) + " 层中毒";
}

// 治疗效果：作用于出牌者，不能超过最大生命。
void HealEffect::apply(BattleState& state, const std::string& sourceId,
                       const std::string& /*targetId*/) const {
    if (Actor* source = state.findActor(sourceId)) {
        const int healed = source->heal(amount_);
        if (healed > 0) {
            state.addLog(state.actorName(*source) + " 恢复 " + std::to_string(healed) + " 点生命");
        }
    }
}

std::string HealEffect::describe() const {
    return "恢复 " + std::to_string(amount_) + " 点生命";
}

// 引爆：消耗目标最多 maxStacks_ 层中毒，每层造成 damagePerStack_ 伤害。
void DetonateEffect::apply(BattleState& state, const std::string& /*sourceId*/,
                           const std::string& targetId) const {
    Actor* target = state.findActor(targetId);
    if (target == nullptr || !target->alive()) {
        return;
    }

    const int stacks = std::min(maxStacks_, target->status(StatusType::Poison));
    if (stacks <= 0) {
        state.addLog("引爆失败：" + state.actorName(*target) + " 没有中毒层数");
        return;
    }

    target->setStatus(StatusType::Poison, target->status(StatusType::Poison) - stacks);
    const int damage = stacks * damagePerStack_;
    const int dealt = target->takeDamage(damage);
    state.addLog("引爆 " + state.actorName(*target) + "：消耗 " + std::to_string(stacks) +
                 " 层中毒，造成 " + std::to_string(dealt) + " 点伤害");
}

std::string DetonateEffect::describe() const {
    return "消耗最多 " + std::to_string(maxStacks_) + " 层中毒，每层造成 " +
           std::to_string(damagePerStack_) + " 点伤害";
}

// 抽牌效果：调用 Deck::draw；手牌满/牌堆空时实际抽到的张数可能少于 count。
void DrawEffect::apply(BattleState& state, const std::string& sourceId,
                       const std::string& /*targetId*/) const {
    auto* owner = state.owner(sourceId);
    if (!owner) return;
    const int drawn = owner->deck.draw(count_, owner->rng);
    state.logFor(*owner, "抽 " + std::to_string(drawn) + " 张牌");
}

std::string DrawEffect::describe() const {
    return "抽 " + std::to_string(count_) + " 张牌";
}

}  // namespace sbire
