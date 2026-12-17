// =============================================================================
// 文件：Classes/data/CardLibrary.cpp
// 职责：卡牌内容库实现。
// 说明：按 ID 造卡，提供初始牌组和角色奖励池。
// 调用关系：GameSession 抽候选，RunState 校验入组，BattleBuilder、两端界面和测试按 ID 造牌。
// =============================================================================

#include "data/CardLibrary.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "core/Card.h"
#include "core/CardFactory.h"
#include "core/Rng.h"
#include "data/CharacterLibrary.h"

namespace sbire {

// 内容库入口：把卡牌 ID 转成 Card；未知 ID 返回 nullptr。
std::shared_ptr<Card> CardLibrary::create(const std::string& id) {
    return createCard(id);
}

// 从角色定义读取初始牌组 ID 列表。
std::vector<std::string> CardLibrary::startingDeck(CharacterId character) {
    return characterDef(character).startingDeck;
}

// 两个角色除基础斩击/防御外，奖励池完全不重叠。
std::vector<std::string> CardLibrary::rewardPool(CharacterId character) {
    if (character == CharacterId::AshDancer) {
        return {"spark",       "feint",       "flurry",     "quick_step",
                "twin_strike", "venom_blade", "poison",     "detonate",
                "poison_cloud", "dance_step", "encore",     "finisher"};
    }
    return {"ember_strike", "ember_veil", "iron_wall",   "heavy_strike",
            "bandage",      "shield_bash", "forge_guard", "lantern_flare",
            "last_light",   "rekindle",    "ash_barrier"};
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

std::vector<std::string> CardLibrary::allCardIds() {
    return sbire::allCardIds();
}

}  // namespace sbire
