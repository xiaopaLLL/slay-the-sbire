#pragma once

#include <string>

namespace ember {

class BattleState;

// 所有卡牌/遗物效果的抽象基类。
// 新增效果时继承 Effect 并实现 apply，不需要修改 BattleEngine 的 switch。
class Effect {
public:
    virtual ~Effect() = default;

    virtual void apply(BattleState& state,
                       const std::string& sourceId,
                       const std::string& targetId) const = 0;

    virtual std::string describe() const = 0;
};

class DamageEffect final : public Effect {
public:
    explicit DamageEffect(int amount) : amount_(amount) {}
    void apply(BattleState& state,
               const std::string& sourceId,
               const std::string& targetId) const override;
    std::string describe() const override;

private:
    int amount_ = 0;
};

class BlockEffect final : public Effect {
public:
    explicit BlockEffect(int amount) : amount_(amount) {}
    void apply(BattleState& state,
               const std::string& sourceId,
               const std::string& targetId) const override;
    std::string describe() const override;

private:
    int amount_ = 0;
};

class PoisonEffect final : public Effect {
public:
    explicit PoisonEffect(int stacks) : stacks_(stacks) {}
    void apply(BattleState& state,
               const std::string& sourceId,
               const std::string& targetId) const override;
    std::string describe() const override;

private:
    int stacks_ = 0;
};

}  // namespace ember
