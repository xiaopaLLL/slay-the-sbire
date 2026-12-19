#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "core/Actor.h"
#include "core/BattleTypes.h"
#include "core/Deck.h"
#include "core/Enemy.h"
#include "core/Relic.h"
#include "core/Rng.h"

namespace sbire {

// 包含一名玩家自己的构筑。每人有独立的随机数流，抽牌不会改变队友的牌序。
struct PlayerSetup {
    CharacterId character = CharacterId::LanternKeeper;
    std::string playerName = "守灯人";
    int playerMaxHp = 70;
    int playerHp = 70;
    std::vector<std::shared_ptr<Card>> deck;
    std::vector<std::unique_ptr<Relic>> relics;
    std::uint32_t seed = 12345;
};

struct BattlePlayer {
    BattlePlayer(PlayerSetup setup, std::string actorId);
    BattlePlayer(BattlePlayer&&) = default;
    BattlePlayer(const BattlePlayer&) = delete;

    CharacterId character;
    std::string name;
    Actor actor;
    Deck deck;
    std::vector<std::unique_ptr<Relic>> relics;
    Rng rng;
    int energy = kEnergyPerTurn;
    int cardsPlayed = 0;
    bool ended = false;
};

// 保存本场的玩家、敌人、牌堆、遗物和回合进度。
// BattleEngine 安排结算时机，效果和遗物通过传入的状态引用更新战况。
class BattleState {
public:
    BattleState(PlayerSetup first, std::optional<PlayerSetup> second,
                std::vector<std::unique_ptr<Enemy>> enemies);
    BattleState(CharacterId character, std::string playerName, int playerMaxHp, int playerHp,
                std::vector<std::unique_ptr<Enemy>> enemies,
                std::vector<std::shared_ptr<Card>> deck,
                std::vector<std::unique_ptr<Relic>> relics, std::uint32_t seed);
    BattleState(const BattleState&) = delete;
    BattleState& operator=(const BattleState&) = delete;

    int playerCount() const { return static_cast<int>(players_.size()); }
    bool cooperative() const { return playerCount() == 2; }
    BattlePlayer& participant(int seat) { return players_.at(seat); }
    const BattlePlayer& participant(int seat) const { return players_.at(seat); }
    BattlePlayer* owner(const std::string& actorId);
    bool teamDefeated() const;
    int highestBlock() const;
    int highestPoison() const;

    // 单机兼容入口。合作战斗中缺少座位属于程序错误，不能悄悄选房主。
    Actor& player() { return solo().actor; }
    const Actor& player() const { return solo().actor; }
    Deck& deck() { return solo().deck; }
    const Deck& deck() const { return solo().deck; }
    std::vector<std::unique_ptr<Relic>>& relics() { return solo().relics; }
    const std::vector<std::unique_ptr<Relic>>& relics() const { return solo().relics; }
    CharacterId character() const { return solo().character; }
    const std::string& playerName() const { return solo().name; }
    Rng& rng() { return solo().rng; }
    int energy() const { return solo().energy; }
    void setEnergy(int amount) { solo().energy = amount; }
    bool spendEnergy(int amount);

    std::vector<std::unique_ptr<Enemy>>& enemies() {
        return enemies_;
    }
    // 读取完整的敌人列表，包含已倒下的敌人。
    const std::vector<std::unique_ptr<Enemy>>& enemies() const {
        return enemies_;
    }

    // 按战斗实例 ID 查找敌人，包含已倒下的敌人，找不到时返回 nullptr。
    Enemy* enemy(const std::string& id);
    // 按相同规则查找敌人，返回 const 指针。
    const Enemy* enemy(const std::string& id) const;

    // 按列表顺序收集存活敌人，返回指向原对象的指针。
    std::vector<Enemy*> aliveEnemies();
    // 按列表顺序返回存活敌人的 const 指针。
    std::vector<const Enemy*> aliveEnemies() const;
    // 当前没有存活敌人时返回 true，供引擎判断胜利。
    bool allEnemiesDead() const;
    // 根据 actor 的实例 ID 判断它是否在本场敌人列表中。
    bool isEnemy(const Actor& actor) const;

    // 先匹配玩家 ID，再查敌人，找不到时返回 nullptr。
    Actor* findActor(const std::string& id);
    // 按相同顺序查找单位，返回 const Actor*。
    const Actor* findActor(const std::string& id) const;
    // 按实例 ID 取单位的显示名，找不到时使用「敌人」。
    std::string actorName(const Actor& actor) const;

    // 读取当前战斗阶段，供引擎校验操作和界面刷新。
    BattlePhase phase() const {
        return phase_;
    }
    // 写入引擎决定的新战斗阶段。
    void setPhase(BattlePhase phase) {
        phase_ = phase;
    }

    // 读取从 1 开始的当前回合编号。
    int turn() const {
        return turn_;
    }
    // 将回合编号加 1。
    void nextTurn() {
        ++turn_;
    }

    // 把一条战斗消息追加到日志末尾。
    void addLog(std::string line);
    void logFor(const BattlePlayer& player, std::string line);
    // 读取按发生顺序保存的日志。
    const std::vector<std::string>& log() const {
        return log_;
    }

private:
    BattlePlayer& solo();
    const BattlePlayer& solo() const;
    std::vector<BattlePlayer> players_;
    std::vector<std::unique_ptr<Enemy>> enemies_;
    BattlePhase phase_ = BattlePhase::BattleStart;  // 当前战斗阶段。
    int turn_ = 1;  // 回合编号从 1 开始。
    std::vector<std::string> log_;  // 按写入顺序保存战斗日志。
};

}  // namespace sbire
