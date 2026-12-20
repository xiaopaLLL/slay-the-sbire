// =============================================================================
// 文件：Classes/core/Card.cpp
// 职责：卡牌对象实现。
// 说明：提供费用/类型/目标/描述查询，并按顺序执行组合的 Effect。
// 调用关系：被 Deck 持有、被 BattleEngine 结算、被 CardWidget/RewardScene 读取。
// =============================================================================

#include "core/Card.h"

#include <utility>

#include "core/BattleState.h"
#include "core/Effect.h"

namespace sbire {

Card::Card(CardDef def) : def_(std::move(def)) {}//Card类的构造函数，传入一个CardDef对象def，使用std::move将其移动到成员变量def_中，从而初始化卡牌对象的属性。

// 供自动战斗/遗物判断卡牌是否包含护盾、抽牌等效果。
bool Card::hasEffect(EffectKind kind) const {
    for (const auto& effect : def_.effects) {
        if (effect && effect->kind() == kind) {
            return true;
        }
    }
    return false;
}

// 仅检查费用；目标合法性由 BattleEngine 统一校验。
bool Card::canPlay(const BattleState& state) const {
    return def_.cost >= 0 && state.energy() >= def_.cost;
}

// 按 CardDef 中 effects 的顺序执行；每个 Effect 自己找 Actor 并改数值。在makecard后，card就带有def_
void Card::play(BattleState& state, const std::string& sourceId,
                const std::string& targetId) const {
    // 各效果共用同一份战斗状态。例如「包扎」先给出牌者加护盾，再恢复生命。
    for (const auto& effect : def_.effects) {
        effect->apply(state, sourceId, targetId);//所有effect都会调用apply方法，但是最后由
        //apply函数会先从state获取当前card的target，然后对actor类型对象target造成影响，调用actor.cpp中各类方法修改血量、护盾等数值，最后在state中写入日志。
    }
}

// 把多个 Effect::describe() 拼成 UI/控制台显示的效果文本。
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
