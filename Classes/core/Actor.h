#pragma once

#include <string>
#include <unordered_map>

#include "core/BattleTypes.h"

namespace sbire {

// 战斗单位的基础对象，保存本场的实例 ID、生命、护盾和状态层数。
// BattleState 直接用 Actor 表示玩家，Enemy 继承 Actor 并保存自己的行动意图。
class Actor {
public:
    Actor(std::string id, int maxHp, int currentHp = -1);  // currentHp 为负数时从满血开始。

    virtual ~Actor() = default;

    const std::string& id() const {
        return id_;
    }
    int hp() const {
        return hp_;
    }
    int maxHp() const {
        return maxHp_;
    }
    int block() const {
        return block_;
    }
    bool alive() const {
        return hp_ > 0;
    }

    // 普通伤害先扣护盾。ignoreBlock 为 true 时直接扣生命，返回实际扣除的生命。
    int takeDamage(int amount, bool ignoreBlock = false);
    void gainBlock(int amount);  // 叠加正数护盾。
    void setBlock(int block);  // 直接设置护盾，最低为 0。
    void clearBlock();

    // 为存活单位恢复生命，最多回到最大生命。返回实际恢复量。
    int heal(int amount);

    void addStatus(StatusType type, int stacks);  // 给指定状态叠加正数层数。
    int status(StatusType type) const;  // 没有该状态时返回 0。
    void setStatus(StatusType type, int stacks);  // 设为指定层数，层数小于等于 0 时移除状态。

    // 由战斗引擎在中毒结算时调用，按当前层数直接扣生命，再减少一层。
    void tickPoison();

protected:
    void setHp(int hp);  // 将当前生命限制在 0 到最大生命之间。

    std::string id_;  // 本场战斗中的实例 ID，例如 player 或 enemy_0。
    int hp_ = 0;
    int maxHp_ = 0;
    int block_ = 0;
    std::unordered_map<StatusType, int> statuses_;  // 状态类型到当前层数的映射。
};

}  // namespace sbire
