// =============================================================================
// 文件：Classes/core/Card.cpp
// 职责：卡牌对象实现。
// 说明：提供费用/类型/目标/描述查询，并按顺序执行组合的 Effect。
// 调用关系：被 Deck 持有、被 BattleEngine 结算、由控制台读取。
// =============================================================================

#include "core/Card.h"

#include <utility>

#include "core/BattleState.h"
#include "core/Effect.h"

namespace sbire {

Card::Card(CardDef def) : def_(std::move(def)) {
    // 自定义卡牌也可以沿用效果给出的说明。
    if (def_.description.empty())
        def_.description = def_.describeEffects();
}

// 供自动战斗/遗物判断卡牌是否包含护盾、抽牌等效果。
bool Card::hasEffect(EffectKind kind) const {
    for (const auto& effect : def_.effects) {
        if (effect && effect->kind() == kind) {
            return true;
        }
    }
    return false;
}

// 仅检查能量；目标合法性由 BattleEngine 统一校验。
bool Card::canPlay(const BattleState& state) const {
    return affordable(state.energy());
}

// 组合牌的所有效果依序作用于同一战场。
void Card::play(BattleState& state, const std::string& sourceId,
                const std::string& targetId) const {
    for (const auto& effect : def_.effects)
        effect->apply(state, sourceId, targetId);
}

// 说明和实际打出的效果顺序一致。
std::string CardDef::describeEffects() const {
    std::string text;
    for (const auto& effect : effects) {
        if (!text.empty())
            text += "，";
        text += effect->describe();
    }
    return text;
}

std::string CardInfo::typeName() const {
    switch (type) {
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
