#pragma once

#include <memory>
#include <string>
#include <vector>

#include "core/BattleTypes.h"

namespace sbire {

class BattleState;
class Effect;

struct CardDef {
    std::string id;
    std::string name;
    int cost = 0;
    CardType type = CardType::Attack;
    TargetType target = TargetType::Enemy;
    std::vector<std::shared_ptr<Effect>> effects;
};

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

    bool hasEffect(EffectKind kind) const;

    bool canPlay(const BattleState& state) const;
    void play(BattleState& state, const std::string& sourceId, const std::string& targetId) const;

    std::string description() const;
    std::string typeName() const;

private:
    CardDef def_;
};

}  // namespace sbire
