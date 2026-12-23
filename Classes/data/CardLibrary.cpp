// =============================================================================
// 文件：Classes/data/CardLibrary.cpp
// 职责：卡牌内容库实现。
// 说明：按 ID 造卡，提供初始牌组和角色奖励池。
// 调用关系：GameSession 抽候选，RunState 校验入组，BattleBuilder 造牌，界面按 ID 查询资料。
// =============================================================================

#include "data/CardLibrary.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "core/Card.h"
#include "core/Effect.h"
#include "core/Rng.h"
#include "data/CharacterLibrary.h"

namespace sbire {

namespace {

// 一份表同时定义静态资料和战斗效果工厂。表只在启动时生成说明，之后查询不分配效果。
using Effects = std::vector<std::shared_ptr<Effect>>;
struct CardRecipe {
    CardInfo info;
    Effects (*build)();
};

CardRecipe recipe(std::string id, std::string name, int cost, CardType type, TargetType target,
                  Effects (*build)()) {
    CardDef def;
    def.id = std::move(id);
    def.name = std::move(name);
    def.cost = cost;
    def.type = type;
    def.target = target;
    def.imagePath = "images/cards/" + def.id + ".png";
    def.soundPath = "audio/cards/" + def.id + ".mp3";
    def.effects = build();
    def.description = def.describeEffects();
    return {std::move(static_cast<CardInfo&>(def)), build};
}

const CardRecipe kCards[] = {
    recipe("strike", "斩击", 1, CardType::Attack, TargetType::Enemy,
           []() -> Effects { return {std::make_shared<DamageEffect>(6)}; }),
    recipe("defend", "防御", 1, CardType::Skill, TargetType::Self,
           []() -> Effects { return {std::make_shared<BlockEffect>(5)}; }),
    recipe("ember_strike", "余烬打击", 1, CardType::Attack, TargetType::Enemy,
           []() -> Effects { return {std::make_shared<DamageEffect>(8)}; }),
    recipe("poison", "剧毒", 1, CardType::Skill, TargetType::Enemy,
           []() -> Effects { return {std::make_shared<PoisonEffect>(5)}; }),
    recipe("detonate", "引爆", 1, CardType::Skill, TargetType::Enemy,
           []() -> Effects { return {std::make_shared<DetonateEffect>(3, 4)}; }),
    recipe("heavy_strike", "重击", 2, CardType::Attack, TargetType::Enemy,
           []() -> Effects { return {std::make_shared<DamageEffect>(14)}; }),
    recipe("twin_strike", "双斩", 1, CardType::Attack, TargetType::Enemy,
           []() -> Effects {
               return {std::make_shared<DamageEffect>(4), std::make_shared<DamageEffect>(4)};
           }),
    recipe("iron_wall", "铁壁", 2, CardType::Skill, TargetType::Self,
           []() -> Effects { return {std::make_shared<BlockEffect>(12)}; }),
    recipe("venom_blade", "毒刃", 1, CardType::Attack, TargetType::Enemy,
           []() -> Effects {
               return {std::make_shared<DamageEffect>(3), std::make_shared<PoisonEffect>(3)};
           }),
    recipe("bandage", "包扎", 1, CardType::Skill, TargetType::Self,
           []() -> Effects {
               return {std::make_shared<BlockEffect>(4), std::make_shared<HealEffect>(4)};
           }),
    recipe("ember_veil", "灯焰", 1, CardType::Skill, TargetType::Self,
           []() -> Effects {
               return {std::make_shared<BlockEffect>(6), std::make_shared<HealEffect>(2)};
           }),
    recipe("poison_cloud", "毒雾", 2, CardType::Skill, TargetType::Enemy,
           []() -> Effects { return {std::make_shared<PoisonEffect>(8)}; }),
    recipe("quick_step", "疾行", 0, CardType::Skill, TargetType::Self,
           []() -> Effects { return {std::make_shared<DrawEffect>(2)}; }),
    recipe("spark", "星火", 0, CardType::Attack, TargetType::Enemy,
           []() -> Effects { return {std::make_shared<DamageEffect>(3)}; }),
    recipe("feint", "虚步", 0, CardType::Skill, TargetType::Self,
           []() -> Effects { return {std::make_shared<BlockEffect>(2)}; }),
    recipe("flurry", "连斩", 1, CardType::Attack, TargetType::Enemy,
           []() -> Effects {
               return {std::make_shared<DamageEffect>(3), std::make_shared<DamageEffect>(3),
                       std::make_shared<DamageEffect>(3)};
           }),
    recipe("shield_bash", "盾击", 1, CardType::Attack, TargetType::Enemy,
           []() -> Effects {
               return {std::make_shared<DamageEffect>(5), std::make_shared<BlockEffect>(4)};
           }),
    recipe("forge_guard", "锻护", 1, CardType::Skill, TargetType::Self,
           []() -> Effects {
               return {std::make_shared<BlockEffect>(5), std::make_shared<DrawEffect>(1)};
           }),
    recipe("lantern_flare", "灯焰迸发", 2, CardType::Attack, TargetType::Enemy,
           []() -> Effects {
               return {std::make_shared<DamageEffect>(10), std::make_shared<DrawEffect>(1)};
           }),
    recipe("last_light", "最后灯火", 2, CardType::Attack, TargetType::Enemy,
           []() -> Effects {
               return {std::make_shared<DamageEffect>(8), std::make_shared<BlockEffect>(8)};
           }),
    recipe("rekindle", "复燃", 1, CardType::Skill, TargetType::Self,
           []() -> Effects {
               return {std::make_shared<HealEffect>(5), std::make_shared<DrawEffect>(1)};
           }),
    recipe("ash_barrier", "灰烬壁垒", 2, CardType::Skill, TargetType::Self,
           []() -> Effects {
               return {std::make_shared<BlockEffect>(10), std::make_shared<HealEffect>(3)};
           }),
    recipe("dance_step", "舞步", 0, CardType::Attack, TargetType::Enemy,
           []() -> Effects {
               return {std::make_shared<DamageEffect>(2), std::make_shared<DrawEffect>(1)};
           }),
    recipe("encore", "返场", 1, CardType::Skill, TargetType::Self,
           []() -> Effects {
               return {std::make_shared<DrawEffect>(1), std::make_shared<BlockEffect>(3)};
           }),
    recipe("finisher", "终舞", 2, CardType::Attack, TargetType::Enemy,
           []() -> Effects {
               return {std::make_shared<DamageEffect>(5), std::make_shared<DamageEffect>(5),
                       std::make_shared<DrawEffect>(1)};
           }),
};

const CardRecipe* findCard(const std::string& id) {
    for (const auto& recipe : kCards) {
        if (id == recipe.info.id)
            return &recipe;
    }
    return nullptr;
}

}  // namespace

const CardInfo* CardLibrary::info(const std::string& id) {
    const auto* entry = findCard(id);
    return entry ? &entry->info : nullptr;
}

std::shared_ptr<Card> CardLibrary::create(const std::string& id) {
    const auto* entry = findCard(id);
    if (!entry)
        return nullptr;
    CardDef def;
    static_cast<CardInfo&>(def) = entry->info;
    def.effects = entry->build();
    return std::make_shared<Card>(std::move(def));
}

bool CardLibrary::contains(const std::string& id) {
    return findCard(id) != nullptr;
}

std::vector<std::string> CardLibrary::allCardIds() {
    std::vector<std::string> ids;
    for (const auto& recipe : kCards) ids.emplace_back(recipe.info.id);
    return ids;
}

// 从角色定义读取初始牌组 ID 列表。
std::vector<std::string> CardLibrary::startingDeck(CharacterId character) {
    return characterDef(character).startingDeck;
}

std::vector<std::string> CardLibrary::rewardPool(CharacterId character) {
    return characterDef(character).rewardPool;
}

// 洗牌后取前 count 张，保证三选一不重复；数量不足时自动截断。
std::vector<std::string> CardLibrary::rewardChoices(Rng& rng, CharacterId character, int count) {
    // 在本次调用的候选列表上洗牌，取前 count 项即可避免重复抽取同一项。
    std::vector<std::string> pool = rewardPool(character);
    std::shuffle(pool.begin(), pool.end(), rng.engine());

    // 将数量限制在 0 到池大小之间，保证 resize 只保留已有的卡牌 ID。
    if (count < 0) {
        count = 0;
    }
    if (count > static_cast<int>(pool.size())) {
        count = static_cast<int>(pool.size());
    }
    pool.resize(count);
    return pool;
}

}  // namespace sbire
