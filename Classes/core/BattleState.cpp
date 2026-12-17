// =============================================================================
// 文件：Classes/core/BattleState.cpp
// 职责：单场战斗状态容器实现。
// 说明：保存玩家、敌人数组、牌堆、遗物、能量、阶段和日志，并提供 actor 查找。
// 调用关系：BattleEngine 持有并调度。牌效和遗物通过可写引用修改战况，界面读取结果。
// =============================================================================

#include "core/BattleState.h"

#include <algorithm>
#include <utility>

#include "core/Card.h"

namespace sbire {

// 玩家沿用开战前的剩余生命。战斗中的受伤和治疗要等流程层显式写回才会影响 RunState。在battleengine的start()里会调用BattleState的构造函数，传入玩家的初始生命值和最大生命值，创建一个Actor对象player_，并将其初始化为玩家的状态。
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

// 按稳定 actor id 查敌人；UI 目标选择、命令 targetId 都依赖它。
Enemy* BattleState::enemy(const std::string& id) {
    for (auto& enemy : enemies_) {
        if (enemy && enemy->id() == id) {  // 先定位对象，存活判断由调用方负责。
            return enemy.get();//返回指向敌人对象的裸指针，方便调用方直接访问敌人的属性和方法。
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

// 返回所有存活敌人；多敌人目标选择和群体效果的前置数据。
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

// 空数组也视为全灭；BattleEngine::start 会阻止空敌人开局。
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

// 玩家和敌人统一查找；Effect/Relic 通过它把 id 解析成 Actor。
Actor* BattleState::findActor(const std::string& id) {
    if (player_.id() == id) {
        return &player_;
    }
    if (Enemy* target = enemy(id)) {  // 敌人继承 Actor，可以用同一接口结算伤害和状态。enemy(id)返回该敌人的裸指针，方便调用方直接访问敌人的属性和方法。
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

// 日志显示名：玩家用 playerName，敌人用 Enemy::name。
std::string BattleState::actorName(const Actor& actor) const {
    if (actor.id() == player_.id()) {
        return playerName_;
    }
    if (const Enemy* target = enemy(actor.id())) {
        return target->name();
    }
    return "敌人";
}

// 扣能量；不足时返回 false，由 BattleEngine 在出牌前先校验。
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
