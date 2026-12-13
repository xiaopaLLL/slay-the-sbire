#pragma once

#include <string>

#include "core/BattleTypes.h"

namespace sbire {

class BattleState;

// 所有卡牌效果的抽象基类。
// 新增效果时继承 Effect 并实现 apply，不需要修改 BattleEngine 的主循环。
class Effect {
public:
    virtual ~Effect() = default;

    virtual EffectKind kind() const = 0;     // 标记效果的类别

    // state 是本场战斗状态，sourceId 和 targetId 分别标识出牌者与目标。
    // 具体效果按需使用这两个 ID，并在 state 中结算结果。
    virtual void apply(BattleState& state, const std::string& sourceId,
                       const std::string& targetId) const = 0;

    virtual std::string describe() const = 0; // 生成卡牌显示用的效果说明
};

class DamageEffect final : public Effect {
public:
    explicit DamageEffect(int amount) : amount_(amount) {}
    EffectKind kind() const override {
        return EffectKind::Damage;
    }
    void apply(BattleState& state, const std::string& sourceId,
               const std::string& targetId) const override;
    std::string describe() const override;

private:
    int amount_ = 0;
};

class BlockEffect final : public Effect {
public:
    explicit BlockEffect(int amount) : amount_(amount) {}
    EffectKind kind() const override {
        return EffectKind::Block;
    }
    void apply(BattleState& state, const std::string& sourceId,
               const std::string& targetId) const override;
    std::string describe() const override;

private:
    int amount_ = 0;
};

class PoisonEffect final : public Effect {
public:
    explicit PoisonEffect(int stacks) : stacks_(stacks) {}
    EffectKind kind() const override {
        return EffectKind::Poison;
    }
    void apply(BattleState& state, const std::string& sourceId,
               const std::string& targetId) const override;
    std::string describe() const override;

private:
    int stacks_ = 0;
};

class HealEffect final : public Effect {
public:
    explicit HealEffect(int amount) : amount_(amount) {}
    EffectKind kind() const override {
        return EffectKind::Heal;
    }
    void apply(BattleState& state, const std::string& sourceId,
               const std::string& targetId) const override;
    std::string describe() const override;

private:
    int amount_ = 0;
};

// 「引爆」消耗目标的中毒层数并造成伤害。伤害可被护盾吸收，区别于回合末中毒。
class DetonateEffect final : public Effect {
public:
    DetonateEffect(int maxStacks, int damagePerStack)
        : maxStacks_(maxStacks), damagePerStack_(damagePerStack) {}
    EffectKind kind() const override {
        return EffectKind::Detonate;
    }
    void apply(BattleState& state, const std::string& sourceId,
               const std::string& targetId) const override;
    std::string describe() const override;

private:
    int maxStacks_ = 0;
    int damagePerStack_ = 0;
};

class DrawEffect final : public Effect {
public:
    explicit DrawEffect(int count) : count_(count) {}
    EffectKind kind() const override {
        return EffectKind::Draw;
    }
    void apply(BattleState& state, const std::string& sourceId,
               const std::string& targetId) const override;
    std::string describe() const override;

private:
    int count_ = 0;
};

}  // namespace sbire
