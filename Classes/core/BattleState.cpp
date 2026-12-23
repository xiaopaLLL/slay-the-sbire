// =============================================================================
// 文件：Classes/core/BattleState.cpp
// 职责：单场战斗状态容器实现。
// 说明：保存玩家、敌人数组、牌堆、遗物、能量、阶段和日志，并提供 actor 查找。
// 调用关系：BattleEngine 持有并调度。牌效和遗物通过可写引用修改战况，界面读取结果。
// =============================================================================

#include "core/BattleState.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "core/Card.h"

namespace sbire {

BattlePlayer::BattlePlayer(PlayerSetup setup, std::string actorId)
    : character(setup.character), name(std::move(setup.playerName)),
      actor(std::move(actorId), setup.playerMaxHp, setup.playerHp),
      relics(std::move(setup.relics)), rng(setup.seed) {
    for (auto& card : setup.deck) deck.addCard(std::move(card));
}

BattleState::BattleState(PlayerSetup first, std::optional<PlayerSetup> second,
                         std::vector<std::unique_ptr<Enemy>> enemies)
    : enemies_(std::move(enemies)) {
    players_.reserve(second ? 2 : 1);
    players_.emplace_back(std::move(first), second ? "player_0" : "player");
    if (second) {
        players_.emplace_back(std::move(*second), "player_1");
        for (auto& enemy : enemies_) {
            if (enemy) enemy->prepareCoop();
        }
    }
}

BattleState::BattleState(CharacterId character, std::string playerName, int playerMaxHp, int playerHp,
                         std::vector<std::unique_ptr<Enemy>> enemies,
                         std::vector<std::shared_ptr<Card>> deck,
                         std::vector<std::unique_ptr<Relic>> relics, std::uint32_t seed)
    : BattleState(PlayerSetup{character, std::move(playerName), playerMaxHp, playerHp,
                              std::move(deck), std::move(relics), seed},
                  std::nullopt, std::move(enemies)) {}

const BattlePlayer& BattleState::solo() const {
    if (cooperative()) throw std::logic_error("co-op action requires a seat");
    return players_.front();
}

BattlePlayer& BattleState::solo() {
    if (cooperative()) throw std::logic_error("co-op action requires a seat");
    return players_.front();
}

BattlePlayer* BattleState::owner(const std::string& id) {
    for (auto& p : players_) {
        if (p.actor.id() == id) return &p;
    }
    return nullptr;
}

bool BattleState::teamDefeated() const {
    return std::none_of(players_.begin(), players_.end(),
                        [](const BattlePlayer& p) { return p.actor.alive(); });
}

int BattleState::highestBlock() const {
    int result = 0;
    for (const auto& p : players_) {
        if (p.actor.alive()) result = std::max(result, p.actor.block());
    }
    return result;
}

int BattleState::highestPoison() const {
    int result = 0;
    for (const auto& p : players_) {
        if (p.actor.alive()) result = std::max(result, p.actor.status(StatusType::Poison));
    }
    return result;
}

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
std::vector<const Enemy*> BattleState::enemies() const {
    std::vector<const Enemy*> result;
    result.reserve(enemies_.size());
    for (const auto& enemy : enemies_)
        result.push_back(enemy.get());
    return result;
}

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

Actor* BattleState::findActor(const std::string& id) {
    if (auto* p = owner(id)) return &p->actor;
    return enemy(id);
}

const Actor* BattleState::findActor(const std::string& id) const {
    for (const auto& p : players_) {
        if (p.actor.id() == id) return &p.actor;
    }
    return enemy(id);
}

std::string BattleState::actorName(const Actor& actor) const {
    for (const auto& p : players_) {
        if (actor.id() == p.actor.id()) return p.name;
    }
    if (const Enemy* target = enemy(actor.id())) return target->name();
    return "敌人";
}

// 扣能量；不足时返回 false，由 BattleEngine 在出牌前先校验。
bool BattleState::spendEnergy(int amount) {
    if (amount < 0 || solo().energy < amount) {
        return false;
    }
    solo().energy -= amount;
    return true;
}

void BattleState::logFor(const BattlePlayer& player, std::string line) {
    if (cooperative()) line = player.name + " · " + line;
    addLog(std::move(line));
}

// 按发生顺序存下消息，供界面及控制台读取。
void BattleState::addLog(std::string line) {
    log_.push_back(std::move(line));
}

}  // namespace sbire
