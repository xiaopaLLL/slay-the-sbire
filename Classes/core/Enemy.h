#pragma once

#include <string>
#include <utility>

#include "core/Actor.h"
#include "core/BattleTypes.h"

namespace sbire {

class BattleState;

// 敌人基类：在 Actor（血量/护盾/状态）之上增加“意图”。
// 派生类只负责 planIntent：根据当前战斗状态算出下一次行动。
class Enemy : public Actor {
public:
    Enemy(std::string id, std::string name, int maxHp, int currentHp = -1)
        : Actor(std::move(id), maxHp, currentHp), name_(std::move(name)) {}

    const std::string& name() const {
        return name_;
    }
    const Intent& intent() const {
        return intent_;
    }

    // 纯虚：派生类实现自己的行动循环。
    // 约定：planIntent 只读状态、不推进 intentIndex，可被反复调用刷新意图。
    virtual void planIntent(const BattleState& state) = 0;

    // 执行完意图后推进循环，再重新 planIntent。
    void advanceIntent() {
        ++intentIndex_;
    }
    int intentIndex() const {
        return intentIndex_;
    }

protected:
    void setIntent(Intent intent) {
        intent_ = std::move(intent);
    }

    std::string name_;
    Intent intent_;
    int intentIndex_ = 0;
};

}  // namespace sbire
