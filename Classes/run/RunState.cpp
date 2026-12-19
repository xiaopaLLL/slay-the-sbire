// =============================================================================
// 文件：Classes/run/RunState.cpp
// 职责：从角色配置建立本局进度，处理战后生命、营火恢复、加牌和获得遗物。
// 调用方：两端通过 GameSession 更新进度。BattleBuilder 只读取进度。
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

// 默认构造和手动重开共用相同的初始化过程，确保两种入口得到相同的初始牌和遗物。
RunState::RunState() {
    startNewRun(CharacterId::LanternKeeper);
}

void RunState::startNewRun(CharacterId character) {
    // def 是角色库中模板的只读引用。只复制这一局会用到的值，后续奖励不会改动模板。
    // 当前调用方传入已登记的角色。若查找失败，角色库回退到首个模板，
    // 但 character_ 仍保存调用方传入的 ID。
    const CharacterDef& def = characterDef(character);
    character_ = character;

    // 先覆盖旧上限，清掉上一局遗物带来的加成，再按新上限回满生命。
    maxHp_ = def.maxHp;
    hp_ = maxHp_;

    // vector 赋值会替换整副旧牌组，保留模板中的顺序和重复张数。
    // 这里没有逐张调用 addCard，因此不会逐张验证 ID，也不会把初始牌算作奖励。
    deck_ = def.startingDeck;
    relics_.clear();
    cardsAdded_ = 0;
    battlesWon_ = 0;
    settledBattleNodes_.clear();

    // 空字符串表示没有初始遗物。先清空旧列表，再按正常获得流程登记初始遗物，
    // 否则上一局已经拥有的同名遗物会被 addRelic 的重复检查拒绝。
    if (!def.startingRelic.empty()) {
        addRelic(def.startingRelic);
    }
}

void RunState::setHp(int hp) {
    // 参数是战斗玩家剩下的生命。内层 min 限制上限，外层 max 将负数截到 0。
    hp_ = std::max(0, std::min(hp, maxHp_));
}

void RunState::heal(int amount) {
    // 营火传入实际可恢复的点数。只处理正数，不检查战斗阶段或是否倒下。
    if (amount > 0) {
        // 即使其他调用方传入较大的恢复量，也不能突破生命上限。
        hp_ = std::min(maxHp_, hp_ + amount);
    }
}

int RunState::restHealAmount() const {
    const int base = std::max(1, maxHp_ * 3 / 10);
    return std::min(base, maxHp_ - hp_);
}

bool RunState::settleBattle(int nodeId, const BattleState& battle) {
    return !battle.cooperative() && settleBattle(nodeId, battle, 0);
}

bool RunState::settleBattle(int nodeId, const BattleState& battle, int seat) {
    if (seat < 0 || seat >= battle.playerCount()) return false;
    const auto phase = battle.phase();
    if (nodeId < 0 || (phase != BattlePhase::Victory && phase != BattlePhase::Defeat)) {
        return false;
    }

    // insert 的第二个返回值表示是否首次插入。先防重再写生命，防止旧战斗
    // 覆盖领奖后的生命加成，也避免同一场胜利被累计两次。
    if (!settledBattleNodes_.insert(nodeId).second) {
        return false;
    }
    setHp(battle.participant(seat).actor.hp());
    if (phase == BattlePhase::Victory) {
        ++battlesWon_;
    }
    return true;
}

bool RunState::addCard(const std::string& id) {
    // create 返回一个临时的 shared_ptr<Card>。空指针表示工厂无法创建这种牌，
    // 此时提前返回，避免牌组和新增张数出现变化。这里不检查本次奖励候选列表。
    if (!CardLibrary::create(id)) {
        return false;
    }

    // 只把 ID 复制到末尾，同名牌也会多占一个位置。下次 makeBattleSetup
    // 会为每个位置重新创建一张牌，本场引擎已经持有的牌组不会随之改变。
    deck_.push_back(id);
    ++cardsAdded_;
    return true;
}

bool RunState::addRelic(const std::string& id) {
    // 先查遗物库中是否登记，再查本局是否已有。两项检查都在写入前完成，
    // 重复领取不会改变遗物顺序，也不会重复触发下面的生命加成。
    if (!isKnownRelic(id) || hasRelic(id)) {
        return false;
    }

    // 保存获得顺序。余烬灯等开战时生效的遗物也要保留 ID，供下一战创建对象。
    relics_.push_back(id);

    // 当前只有灰烬护符在获得时增加生命。这个加成在本局只结算一次，
    // 后续开战直接复制更新过的 maxHp_ 和 hp_，无需再次计算。
    const int bonus = relicMaxHpBonus(id);
    if (bonus > 0) {
        // 两项同加，已损失的生命不变。48/70 加 8 后为 56/78，仍缺 22 点。
        maxHp_ += bonus;
        hp_ += bonus;
    }
    return true;
}

bool RunState::hasRelic(const std::string& id) const {
    // find 从头到尾比较 ID，找不到时返回 end()。结果与 end() 不同就表示已经拥有。
    // 生成候选时用它排除已持有项，真正领取时 addRelic 还会再检查一次。
    return std::find(relics_.begin(), relics_.end(), id) != relics_.end();
}

}  // namespace sbire
