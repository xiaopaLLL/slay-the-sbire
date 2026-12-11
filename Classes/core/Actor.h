#pragma once

#include <string>
#include <unordered_map>

#include "core/BattleTypes.h"

namespace sbire {

// 战斗中的角色基类：玩家和敌人共享血量、护盾、状态层数。
// 具体差异（能量、牌组、意图）由 Player / Enemy 派生类提供。
class Actor {
public:
    Actor(std::string id, int maxHp, int currentHp = -1);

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

    // 返回实际扣除的血量。ignoreBlock=true 时护盾不吸收（例如中毒）。
    int takeDamage(int amount, bool ignoreBlock = false);
    void gainBlock(int amount);
    void setBlock(int block);
    void clearBlock();

    // 返回实际恢复的血量，不会超过最大生命。
    int heal(int amount);

    void addStatus(StatusType type, int stacks);
    int status(StatusType type) const;
    void setStatus(StatusType type, int stacks);

    // 回合结束：中毒直接扣血（无视护盾），然后层数 -1。
    void tickPoison();

protected:
    void setHp(int hp);

    std::string id_;
    int hp_ = 0;
    int maxHp_ = 0;
    int block_ = 0;
    std::unordered_map<StatusType, int> statuses_;
};

}  // namespace sbire
