#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/Actor.h"
#include "core/BattleTypes.h"
#include "core/Deck.h"
#include "core/Enemy.h"
#include "core/Relic.h"
#include "core/Rng.h"

namespace sbire {

// 保存本场的玩家、敌人、牌堆、遗物和回合进度。
// BattleEngine 安排结算时机，效果和遗物通过传入的状态引用更新战况。
class BattleState {
public:
    // 用开战参数建立玩家，接收敌人、牌堆、遗物和随机种子。
    BattleState(CharacterId character, std::string playerName, int playerMaxHp, int playerHp,
                std::vector<std::unique_ptr<Enemy>> enemies,
                std::vector<std::shared_ptr<Card>> deck,
                std::vector<std::unique_ptr<Relic>> relics, std::uint32_t seed);

    // 删除拷贝构造，让本场敌人和遗物保持独占所有权。
    BattleState(const BattleState&) = delete;
    // 删除拷贝赋值，由引擎在开战时创建新的状态对象。
    BattleState& operator=(const BattleState&) = delete;

    // 返回玩家对象，供引擎和效果更新生命、护盾及状态。
    Actor& player() {
        return player_;
    }
    // 读取玩家的生命、护盾和状态。
    const Actor& player() const {
        return player_;
    }

    // 返回本场敌人列表，供战斗流程逐个处理敌人。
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

    // 返回本场牌堆，供引擎和效果抽牌、移牌或弃牌。
    Deck& deck() {
        return deck_;
    }
    // 读取牌堆信息，比如手牌和各牌堆张数。
    const Deck& deck() const {
        return deck_;
    }

    // 返回本场遗物列表，供引擎按获得顺序触发回调。
    std::vector<std::unique_ptr<Relic>>& relics() {
        return relics_;
    }
    // 读取本场已有的遗物列表。
    const std::vector<std::unique_ptr<Relic>>& relics() const {
        return relics_;
    }

    // 读取玩家的角色定义 ID，例如 LanternKeeper。
    CharacterId character() const {
        return character_;
    }
    // 读取玩家的显示名。
    const std::string& playerName() const {
        return playerName_;
    }

    // 返回本场随机数生成器，供洗牌和抽牌重洗使用。
    Rng& rng() {
        return rng_;
    }

    // 先匹配玩家 ID，再查敌人，找不到时返回 nullptr。
    Actor* findActor(const std::string& id);
    // 按相同顺序查找单位，返回 const Actor*。
    const Actor* findActor(const std::string& id) const;
    // 按实例 ID 取单位的显示名，找不到时使用「敌人」。
    std::string actorName(const Actor& actor) const;

    // 读取玩家当前可用的能量。
    int energy() const {
        return energy_;
    }
    // 直接设置能量，例如玩家回合开始时恢复能量。
    void setEnergy(int energy) {
        energy_ = energy;
    }
    // 能量足够且费用为非负数时扣费，返回是否成功。
    bool spendEnergy(int amount);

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
    // 读取按发生顺序保存的日志。
    const std::vector<std::string>& log() const {
        return log_;
    }

private:
    CharacterId character_ = CharacterId::LanternKeeper;  // 玩家选择的角色定义 ID。
    std::string playerName_;  // 玩家显示名。
    Actor player_;  // 本场玩家的生命、护盾和状态，实例 ID 固定为 player。
    std::vector<std::unique_ptr<Enemy>> enemies_;  // 持有敌人对象，按实例 ID 查找。
    Deck deck_;  // 本场的抽牌堆、手牌和弃牌堆。
    std::vector<std::unique_ptr<Relic>> relics_;  // 按获得顺序保存本场遗物对象。
    Rng rng_;  // 本场洗牌和抽牌所用的随机数生成器。
    int energy_ = kEnergyPerTurn;  // 玩家当前可用的能量。
    BattlePhase phase_ = BattlePhase::BattleStart;  // 当前战斗阶段。
    int turn_ = 1;  // 回合编号从 1 开始。
    std::vector<std::string> log_;  // 按写入顺序保存战斗日志。
};

}  // namespace sbire
