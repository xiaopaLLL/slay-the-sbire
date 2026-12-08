#include "core/Card.h"

#include <utility>

#include "core/BattleState.h"
#include "core/Effect.h"

namespace ember {

Card::Card(CardDef def) : def_(std::move(def)) {}

bool Card::hasEffect(EffectKind kind) const {
    for (const auto& effect : def_.effects) {
        if (effect && effect->kind() == kind) {
            return true;
        }
    }
    return false;
}

bool Card::canPlay(const BattleState& state) const {
    return state.energy() >= def_.cost;
}

void Card::play(BattleState& state,
                const std::string& sourceId,
                const std::string& targetId) const {
    for (const auto& effect : def_.effects) {
        effect->apply(state, sourceId, targetId);
    }
}

std::string Card::description() const {
    std::string text;
    for (const auto& effect : def_.effects) {
        if (!text.empty()) {
            text += "，";
        }
        text += effect->describe();
    }
    return text;
}

std::string Card::typeName() const {
    switch (def_.type) {
        case CardType::Attack:
            return "攻击";
        case CardType::Skill:
            return "技能";
        case CardType::Power:
            return "能力";
    }
    return "未知";
}

}  // namespace ember
