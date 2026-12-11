#include "core/BattleState.h"

#include <algorithm>
#include <utility>

#include "core/Card.h"

namespace sbire {

// 接收开战数据，为玩家建立固定实例 ID，并把传入的牌装进抽牌堆。
BattleState::BattleState(CharacterId character, std::string playerName, int playerMaxHp,
                         int playerHp, std::vector<std::unique_ptr<Enemy>> enemies,
                         std::vector<std::shared_ptr<Card>> deck,
                         std::vector<std::unique_ptr<Relic>> relics, std::uint32_t seed)
    : character_(character),
      playerName_(std::move(playerName)),
      player_("player", playerMaxHp, playerHp),  // 使用开战时传入的当前生命和最大生命。
      enemies_(std::move(enemies)),
      relics_(std::move(relics)),
      rng_(seed) {
    for (auto& card : deck) {  // 把组装好的牌逐张放进本场抽牌堆。
        deck_.addCard(std::move(card));
    }
}

// 逐个比较敌人的实例 ID，匹配到后返回本场已有的对象。
Enemy* BattleState::enemy(const std::string& id) {
    for (auto& enemy : enemies_) {
        if (enemy && enemy->id() == id) {  // 先定位对象，存活判断由调用方负责。
            return enemy.get();
        }
    }
    return nullptr;
}

// const 版本使用相同的 ID 查找规则，返回 const Enemy*。
const Enemy* BattleState::enemy(const std::string& id) const {
    for (const auto& enemy : enemies_) {
        if (enemy && enemy->id() == id) {
            return enemy.get();
        }
    }
    return nullptr;
}

// 按敌人原有顺序挑出存活对象，供选目标等逻辑使用。
std::vector<Enemy*> BattleState::aliveEnemies() {
    std::vector<Enemy*> result;
    for (auto& enemy : enemies_) {
        if (enemy && enemy->alive()) {
            result.push_back(enemy.get());
        }
    }
    return result;
}

// 为读取战况的调用方返回存活敌人的 const 指针列表。
std::vector<const Enemy*> BattleState::aliveEnemies() const {
    std::vector<const Enemy*> result;
    for (const auto& enemy : enemies_) {
        if (enemy && enemy->alive()) {
            result.push_back(enemy.get());
        }
    }
    return result;
}

// 找到任意一个存活敌人就返回 false，全部倒下时返回 true。
bool BattleState::allEnemiesDead() const {
    for (const auto& enemy : enemies_) {
        if (enemy && enemy->alive()) {
            return false;
        }
    }
    return true;
}

// 用 Actor 的实例 ID 查询敌人列表，命中即属于本场敌人。
bool BattleState::isEnemy(const Actor& actor) const {
    return enemy(actor.id()) != nullptr;
}

// 先匹配玩家 ID，再查敌人，两处都未命中时返回 nullptr。
Actor* BattleState::findActor(const std::string& id) {
    if (player_.id() == id) {
        return &player_;
    }
    if (Enemy* target = enemy(id)) {  // 敌人继承 Actor，可以用同一接口结算伤害和状态。
        return target;
    }
    return nullptr;
}

// const 版本沿用玩家优先的查找顺序，返回 const Actor*。
const Actor* BattleState::findActor(const std::string& id) const {
    if (player_.id() == id) {
        return &player_;
    }
    if (const Enemy* target = enemy(id)) {
        return target;
    }
    return nullptr;
}

// 将战斗实例 ID 对应到玩家或敌人的显示名，供日志使用。
std::string BattleState::actorName(const Actor& actor) const {
    if (actor.id() == player_.id()) {
        return playerName_;
    }
    if (const Enemy* target = enemy(actor.id())) {
        return target->name();
    }
    return "敌人";
}

// 先检查费用和余额，校验通过后才扣除能量。
bool BattleState::spendEnergy(int amount) {
    if (amount < 0 || energy_ < amount) {
        return false;
    }
    energy_ -= amount;
    return true;
}

// 按发生顺序存下消息，供界面及控制台读取。
void BattleState::addLog(std::string line) {
    log_.push_back(std::move(line));
}

}  // namespace sbire
