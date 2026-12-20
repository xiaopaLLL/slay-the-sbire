#pragma once

#include <string>
#include <utility>

#include "core/Actor.h"
#include "core/BattleTypes.h"

namespace sbire {

class BattleState;

// 在 Actor 的生命、护盾和状态之外，保存敌人名称、下一步意图和行动序号。
// 具体敌人决定要做什么，BattleEngine 负责在敌方阶段执行。
class Enemy : public Actor {
public:
    // id 是本场战斗中的实例 ID。currentHp 为负时由 Actor 按满血初始化。
    // templateId 是敌人模板资源键（如 "ash_wolf"），用于贴图等表现层查找。
    Enemy(std::string id, std::string name, int maxHp, int currentHp = -1,
          std::string templateId = {})
        : Actor(std::move(id), maxHp, currentHp),
          name_(std::move(name)),
          templateId_(std::move(templateId)) {}

    const std::string& name() const {
        return name_;
    }
    const std::string& templateId() const {
        return templateId_;
    }
    // 界面和引擎都读取同一份意图，分别用来显示和结算。
    const Intent& intent() const {
        return intent_;
    }

    // 具体敌人在当前行动序号上用最新战况重算意图，再用 setIntent 保存。
    // 玩家每张牌结算后都可能触发刷新。保留序号，敌人才能在同一步变招而不跳过循环中的动作。
    virtual void planIntent(const BattleState& state) = 0;

    // BattleEngine 执行完这名敌人的动作后才推进序号。下次规划时从新位置选动作。
    // 在难度加值生效后调用一次。队员倒下不会改变上限或行动倍率。
    void prepareCoop() {
        if (coop_) return;
        coop_ = true;
        maxHp_ = (maxHp_ * 22 + 5) / 10;
        hp_ = (hp_ * 22 + 5) / 10;
    }

    void advanceIntent() {
        ++intentIndex_;
    }
    // 具体敌人用序号对循环长度取余，找到当前应执行的一步。
    int intentIndex() const {
        return intentIndex_;
    }

protected:
    // 只替换这一步的行动计划，保留行动序号。
    void setIntent(Intent intent) {
        if (coop_) intent.block *= 2;
        intent_ = std::move(intent);
    }

    std::string name_;
    std::string templateId_;
    Intent intent_;
    int intentIndex_ = 0;
    bool coop_ = false;
};

}  // namespace sbire
