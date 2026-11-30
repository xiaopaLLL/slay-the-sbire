#include "core/Effect.h"

#include <string>

#include "core/Actor.h"
#include "core/BattleState.h"

namespace ember {

void DamageEffect::apply(BattleState& state,
                         const std::string& /*sourceId*/,
                         const std::string& targetId) const {
    if (Actor* target = state.findActor(targetId)) {
        target->takeDamage(amount_);
    }
}

std::string DamageEffect::describe() const {
    return "造成 " + std::to_string(amount_) + " 点伤害";
}

void BlockEffect::apply(BattleState& state,
                        const std::string& sourceId,
                        const std::string& /*targetId*/) const {
    if (Actor* source = state.findActor(sourceId)) {
        source->gainBlock(amount_);
    }
}

std::string BlockEffect::describe() const {
    return "获得 " + std::to_string(amount_) + " 点护盾";
}

void PoisonEffect::apply(BattleState& state,
                         const std::string& /*sourceId*/,
                         const std::string& targetId) const {
    if (Actor* target = state.findActor(targetId)) {
        target->addStatus(StatusType::Poison, stacks_);
    }
}

std::string PoisonEffect::describe() const {
    return "施加 " + std::to_string(stacks_) + " 层中毒";
}

}  // namespace ember
