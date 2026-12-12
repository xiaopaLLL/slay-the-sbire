// =============================================================================
// 文件：Classes/run/RunState.cpp
// 职责：跨战斗状态实现。
// 说明：保存角色、生命、牌组 ID、遗物 ID 和统计，处理加卡/加遗物/治疗。
// 调用关系：被 ActRunner/GameSession/BattleBuilder/场景和测试使用。
// =============================================================================

#include "run/RunState.h"

#include <algorithm>
#include <string>
#include <vector>

#include "core/BattleState.h"
#include "data/CardLibrary.h"
#include "data/CharacterLibrary.h"
#include "data/RelicLibrary.h"

namespace sbire {

// 默认构造为守灯人新局，保证 GameSession/测试拿到可用状态。
RunState::RunState() {
    startNewRun(CharacterId::LanternKeeper);
}

// 新局初始化：角色生命、初始牌组、初始遗物、统计清零。
void RunState::startNewRun(CharacterId character) {
    const CharacterDef& def = characterDef(character);
    character_ = character;
    maxHp_ = def.maxHp;
    hp_ = maxHp_;
    deck_ = def.startingDeck;
    relics_.clear();
    cardsAdded_ = 0;
    battlesWon_ = 0;
    settledBattleNodes_.clear();

    if (!def.startingRelic.empty()) {
        addRelic(def.startingRelic);
    }
}

// 战斗后同步 HP；限制在 [0,maxHp]。
void RunState::setHp(int hp) {
    hp_ = std::max(0, std::min(hp, maxHp_));
}

// 营火等战斗外治疗，最多回满。
void RunState::heal(int amount) {
    if (amount > 0) {
        hp_ = std::min(maxHp_, hp_ + amount);
    }
}

int RunState::restHealAmount() const {
    const int base = std::max(1, maxHp_ * 3 / 10);
    return std::min(base, maxHp_ - hp_);
}

bool RunState::settleBattle(int nodeId, const BattleState& battle) {
    const auto phase = battle.phase();
    if (nodeId < 0 || (phase != BattlePhase::Victory && phase != BattlePhase::Defeat)) {
        return false;
    }

    // insert 的第二个返回值表示是否首次插入。先防重再写生命，防止旧战斗
    // 覆盖领奖后的生命加成，也避免同一场胜利被累计两次。
    if (!settledBattleNodes_.insert(nodeId).second) {
        return false;
    }
    setHp(battle.player().hp());
    if (phase == BattlePhase::Victory) {
        ++battlesWon_;
    }
    return true;
}

// 战后加卡：先校验 ID 合法，再写入牌组并增加 cardsAdded_。
bool RunState::addCard(const std::string& id) {
    if (!CardLibrary::create(id)) {
        return false;
    }
    deck_.push_back(id);
    ++cardsAdded_;
    return true;
}

// 获得遗物：去重、写入列表，并应用 relicMaxHpBonus（灰烬护符 +8）。
bool RunState::addRelic(const std::string& id) {
    if (!isKnownRelic(id) || hasRelic(id)) {
        return false;
    }

    relics_.push_back(id);
    const int bonus = relicMaxHpBonus(id);
    if (bonus > 0) {
        maxHp_ += bonus;
        hp_ += bonus;
    }
    return true;
}

// 遗物奖励过滤已拥有项。
bool RunState::hasRelic(const std::string& id) const {
    return std::find(relics_.begin(), relics_.end(), id) != relics_.end();
}

}  // namespace sbire
