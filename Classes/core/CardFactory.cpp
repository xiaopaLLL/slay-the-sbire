#include "core/CardFactory.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/Card.h"
#include "core/Effect.h"

namespace ember {
namespace {

std::shared_ptr<Card> makeCard(std::string id,
                               std::string name,
                               int cost,
                               CardType type,
                               TargetType target,
                               std::vector<std::shared_ptr<Effect>> effects) {
    CardDef def;
    def.id = std::move(id);
    def.name = std::move(name);
    def.cost = cost;
    def.type = type;
    def.target = target;
    def.effects = std::move(effects);
    return std::make_shared<Card>(std::move(def));
}

}  // namespace

std::shared_ptr<Card> createCard(const std::string& id) {
    if (id == "strike") {
        return makeCard("strike", "斩击", 1, CardType::Attack, TargetType::Enemy,
                        {std::make_shared<DamageEffect>(6)});
    }
    if (id == "defend") {
        return makeCard("defend", "防御", 1, CardType::Skill, TargetType::Self,
                        {std::make_shared<BlockEffect>(5)});
    }
    if (id == "ember_strike") {
        return makeCard("ember_strike", "余烬打击", 1, CardType::Attack, TargetType::Enemy,
                        {std::make_shared<DamageEffect>(8)});
    }
    if (id == "poison") {
        return makeCard("poison", "剧毒", 1, CardType::Skill, TargetType::Enemy,
                        {std::make_shared<PoisonEffect>(5)});
    }
    if (id == "detonate") {
        return makeCard("detonate", "引爆", 1, CardType::Skill, TargetType::Enemy,
                        {std::make_shared<DetonateEffect>(3, 4)});
    }
    if (id == "heavy_strike") {
        return makeCard("heavy_strike", "重击", 2, CardType::Attack, TargetType::Enemy,
                        {std::make_shared<DamageEffect>(14)});
    }
    if (id == "twin_strike") {
        return makeCard("twin_strike", "双斩", 1, CardType::Attack, TargetType::Enemy,
                        {std::make_shared<DamageEffect>(4),
                         std::make_shared<DamageEffect>(4)});
    }
    if (id == "iron_wall") {
        return makeCard("iron_wall", "铁壁", 2, CardType::Skill, TargetType::Self,
                        {std::make_shared<BlockEffect>(12)});
    }
    if (id == "venom_blade") {
        return makeCard("venom_blade", "毒刃", 1, CardType::Attack, TargetType::Enemy,
                        {std::make_shared<DamageEffect>(3),
                         std::make_shared<PoisonEffect>(3)});
    }
    if (id == "bandage") {
        return makeCard("bandage", "包扎", 1, CardType::Skill, TargetType::Self,
                        {std::make_shared<BlockEffect>(4),
                         std::make_shared<HealEffect>(4)});
    }
    if (id == "ember_veil") {
        return makeCard("ember_veil", "灯焰", 1, CardType::Skill, TargetType::Self,
                        {std::make_shared<BlockEffect>(6),
                         std::make_shared<HealEffect>(2)});
    }
    if (id == "poison_cloud") {
        return makeCard("poison_cloud", "毒雾", 2, CardType::Skill, TargetType::Enemy,
                        {std::make_shared<PoisonEffect>(8)});
    }
    if (id == "quick_step") {
        return makeCard("quick_step", "疾行", 0, CardType::Skill, TargetType::Self,
                        {std::make_shared<DrawEffect>(2)});
    }
    return nullptr;
}

bool isKnownCard(const std::string& id) {
    return createCard(id) != nullptr;
}

std::vector<std::string> allCardIds() {
    return {
        "strike",     "defend",      "ember_strike", "poison", "detonate",
        "heavy_strike", "twin_strike", "iron_wall",   "venom_blade", "bandage",
        "ember_veil", "poison_cloud", "quick_step",
    };
}

}  // namespace ember
