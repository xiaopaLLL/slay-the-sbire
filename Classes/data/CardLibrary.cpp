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

std::shared_ptr<Card> CardLibrary::create(const std::string& id) {
    return createCard(id);
}

std::vector<std::string> CardLibrary::startingDeck(CharacterId character) {
    return characterDef(character).startingDeck;
}

std::vector<std::string> CardLibrary::rewardPool(CharacterId /*character*/) {
    // 初始牌斩击、防御和余烬打击不进入战后奖池。
    return {"heavy_strike", "twin_strike", "iron_wall",   "bandage",      "ember_veil",
            "quick_step",   "poison",      "venom_blade", "poison_cloud", "detonate"};
}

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
