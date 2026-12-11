#include "core/Card.h"

#include <utility>

#include "core/BattleState.h"
#include "core/Effect.h"

namespace sbire {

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

void Card::play(BattleState& state, const std::string& sourceId,
                const std::string& targetId) const {
    // 各效果共用同一份战斗状态。例如「包扎」先给出牌者加护盾，再恢复生命。
    for (const auto& effect : def_.effects) {
        effect->apply(state, sourceId, targetId);
    }
}

std::string Card::description() const {
    // 复用每个效果自身的说明，组合牌按 结算顺序 用逗号连接各段。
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

}  // namespace sbire
