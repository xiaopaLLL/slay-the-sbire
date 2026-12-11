#pragma once

#include <memory>
#include <string>
#include <vector>

#include "core/BattleTypes.h"

namespace sbire {

class BattleState;
class Effect;

struct CardDef {
    std::string id;  // 卡牌工厂和整局牌组使用的牌种 ID。
    std::string name;  // 界面和控制台显示的名称。
    int cost = 0;  // 打出这张牌消耗的能量。
    CardType type = CardType::Attack;  // 攻击、技能或能力等类型。
    TargetType target = TargetType::Enemy;  // 出牌时所需的目标类型。
    std::vector<std::shared_ptr<Effect>> effects;  // 工厂按结算顺序填入效果对象。
};

// 持有一份卡牌定义，为界面和战斗规则提供属性、说明与效果执行接口。
class Card {
public:
    explicit Card(CardDef def);

    const std::string& id() const {
        return def_.id;
    }
    const std::string& name() const {
        return def_.name;
    }
    int cost() const {
        return def_.cost;
    }
    CardType type() const {
        return def_.type;
    }
    TargetType target() const {
        return def_.target;
    }
    const std::vector<std::shared_ptr<Effect>>& effects() const {
        return def_.effects;
    }

    // 自动出牌用它判断一张牌是否包含护盾、抽牌等效果。
    bool hasEffect(EffectKind kind) const;

    // 检查当前能量是否付得起费用。
    bool canPlay(const BattleState& state) const;

    // 将出牌者和目标的战斗实例 ID 传给效果，由效果修改当前战斗状态。
    // BattleEngine 负责扣费、移动卡牌、触发遗物和检查胜负。
    void play(BattleState& state, const std::string& sourceId, const std::string& targetId) const;

    // 分别提供效果说明和卡牌类型的显示文字。
    std::string description() const;
    std::string typeName() const;

private:
    CardDef def_;
};

}  // namespace sbire
