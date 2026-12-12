// =============================================================================
// 文件：Classes/core/Actor.cpp
// 职责：战斗角色基类实现。
// 说明：维护血量、护盾、状态层数，提供受伤/治疗/中毒结算。
// 调用关系：被 BattleState 持有；Effect、Enemy、BattleEngine 通过它修改角色数值。
// =============================================================================

#include "core/Actor.h"

#include <algorithm>
#include <utility>

namespace sbire {

// 构造：把传入生命值限制在 [0,maxHp]；currentHp<0 表示满血。
Actor::Actor(std::string id, int maxHp, int currentHp)
    : id_(std::move(id)),
      hp_(currentHp < 0 ? maxHp : std::max(0, std::min(currentHp, maxHp))),  // 传入剩余生命时限制取值范围。
      maxHp_(maxHp) {}

// 伤害入口：默认先扣护盾再扣血；ignoreBlock=true 时供中毒等真实伤害使用。
// 返回实际扣除的生命值，调用方用它写日志/判断死亡。
int Actor::takeDamage(int amount, bool ignoreBlock) {
    if (amount <= 0 || hp_ <= 0) {
        return 0;
    }

    int remaining = amount;  // 还需结算的伤害，护盾吸收后再用于扣生命。
    if (!ignoreBlock && block_ > 0) {
        const int absorbed = std::min(block_, remaining);
        block_ -= absorbed;
        remaining -= absorbed;
    }

    const int dealt = std::min(hp_, remaining);  // 实际扣血量以目标剩余生命为上限。
    hp_ -= dealt;
    return dealt;
}

// 这里只累加正数。承伤时 takeDamage 消耗护盾，跨回合保留量由引擎决定。
void Actor::gainBlock(int amount) {
    if (amount > 0) {
        block_ += amount;
    }
}

void Actor::setBlock(int block) {
    block_ = std::max(0, block);
}

// 回合开始/敌人行动前清空护盾；守灯人保留一半的逻辑在 BattleEngine。
void Actor::clearBlock() {
    block_ = 0;
}

// 治疗不超过最大生命；返回实际恢复量。
int Actor::heal(int amount) {
    if (amount <= 0 || hp_ <= 0) {
        return 0;
    }
    const int before = hp_;  // 记录治疗前的生命，用于计算实际恢复量。
    hp_ = std::min(maxHp_, hp_ + amount);
    return hp_ - before;
}

// 状态层数叠加；中毒/力量都走这里。
void Actor::addStatus(StatusType type, int stacks) {
    if (stacks <= 0) {
        return;
    }
    statuses_[type] += stacks;
}

// 查询状态层数；不存在时返回 0，避免调用方判空。
int Actor::status(StatusType type) const {
    const auto it = statuses_.find(type);
    return it == statuses_.end() ? 0 : it->second;
}

void Actor::setStatus(StatusType type, int stacks) {
    if (stacks <= 0) {
        statuses_.erase(type);  // 层数归零后移除该状态的记录。
    } else {
        statuses_[type] = stacks;
    }
}

// 回合结束的中毒结算：按当前层数扣血（无视护盾），然后层数 -1。
void Actor::tickPoison() {
    const int poison = status(StatusType::Poison);
    if (poison <= 0) {
        return;
    }
    takeDamage(poison, /*ignoreBlock=*/true);  // 按当前层数扣生命，保留护盾。
    setStatus(StatusType::Poison, poison - 1);  // 扣血完成后再衰减一层。
}

void Actor::setHp(int hp) {
    hp_ = std::max(0, std::min(hp, maxHp_));
}

}  // namespace sbire
