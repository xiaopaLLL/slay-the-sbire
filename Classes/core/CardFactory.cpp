// =============================================================================
// 文件：Classes/core/CardFactory.cpp
// 职责：卡牌内容工厂实现。
// 说明：把字符串卡牌 ID 转成 CardDef + Effect 组合，是当前版本的硬编码内容源。
// 调用关系：被 CardLibrary 调用；CardLibrary 再服务 RunState/BattleBuilder/奖励界面。
// =============================================================================

#include "core/CardFactory.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/Card.h"
#include "core/Effect.h"

namespace sbire {
namespace {

// 将牌种的属性和效果组装成 CardDef。Card::play() 沿用效果列表的顺序结算。
// imagePath / soundPath 为空时按牌种 ID 自动填充默认相对路径。
std::shared_ptr<Card> makeCard(std::string id, std::string name, int cost, CardType type,
                               TargetType target, std::vector<std::shared_ptr<Effect>> effects,
                               std::string imagePath = {}, std::string soundPath = {}) {
    CardDef def;
    def.id = std::move(id);
    def.name = std::move(name);
    def.cost = cost;
    def.type = type;
    def.target = target;
    def.effects = std::move(effects);
    def.imagePath = imagePath.empty() ? defaultCardImagePath(def.id) : std::move(imagePath);
    def.soundPath = soundPath.empty() ? defaultCardSoundPath(def.id) : std::move(soundPath);
    return std::make_shared<Card>(std::move(def));
}

}  // namespace

// 每个分支定义一种牌。用同一 ID 调用多次，每次都创建独立的卡牌对象。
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
        // 两个 DamageEffect 会分别结算，护盾也按攻击段数逐次扣除。
        return makeCard("twin_strike", "双斩", 1, CardType::Attack, TargetType::Enemy,
                        {std::make_shared<DamageEffect>(4), std::make_shared<DamageEffect>(4)});
    }
    if (id == "iron_wall") {
        return makeCard("iron_wall", "铁壁", 2, CardType::Skill, TargetType::Self,
                        {std::make_shared<BlockEffect>(12)});
    }
    if (id == "venom_blade") {
        return makeCard("venom_blade", "毒刃", 1, CardType::Attack, TargetType::Enemy,
                        {std::make_shared<DamageEffect>(3), std::make_shared<PoisonEffect>(3)});
    }
    if (id == "bandage") {
        return makeCard("bandage", "包扎", 1, CardType::Skill, TargetType::Self,
                        {std::make_shared<BlockEffect>(4), std::make_shared<HealEffect>(4)});
    }
    if (id == "ember_veil") {
        return makeCard("ember_veil", "灯焰", 1, CardType::Skill, TargetType::Self,
                        {std::make_shared<BlockEffect>(6), std::make_shared<HealEffect>(2)});
    }
    if (id == "poison_cloud") {
        return makeCard("poison_cloud", "毒雾", 2, CardType::Skill, TargetType::Enemy,
                        {std::make_shared<PoisonEffect>(8)});
    }
    if (id == "quick_step") {
        return makeCard("quick_step", "疾行", 0, CardType::Skill, TargetType::Self,
                        {std::make_shared<DrawEffect>(2)});
    }
    if (id == "spark") {
        return makeCard("spark", "星火", 0, CardType::Attack, TargetType::Enemy,
                        {std::make_shared<DamageEffect>(3)});
    }
    if (id == "feint") {
        return makeCard("feint", "虚步", 0, CardType::Skill, TargetType::Self,
                        {std::make_shared<BlockEffect>(2)});
    }
    if (id == "flurry") {
        return makeCard("flurry", "连斩", 1, CardType::Attack, TargetType::Enemy,
                        {std::make_shared<DamageEffect>(4), std::make_shared<DamageEffect>(4)});
    }
    return nullptr;
}

// 复用创建逻辑检查 ID，已知 ID 会在这次检查中创建一个临时卡牌对象。
bool isKnownCard(const std::string& id) {
    return createCard(id) != nullptr;
}

// 新增牌种时，这份目录和 createCard() 中的创建分支一起更新。
std::vector<std::string> allCardIds() {
    return {
        "strike",       "defend",       "ember_strike", "poison",      "detonate",
        "heavy_strike", "twin_strike",  "iron_wall",    "venom_blade", "bandage",
        "ember_veil",   "poison_cloud", "quick_step",   "spark",       "feint",
        "flurry",
    };
}

std::string defaultCardImagePath(const std::string& id) {
    if (id.empty()) {
        return {};
    }
    return "images/cards/" + id + ".png";
}

std::string defaultCardSoundPath(const std::string& id) {
    if (id.empty()) {
        return {};
    }
    return "audio/cards/" + id + ".mp3";
}

}  // namespace sbire
