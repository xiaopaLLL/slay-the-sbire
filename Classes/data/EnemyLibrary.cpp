#include "data/EnemyLibrary.h"

#include <memory>
#include <string>
#include <utility>

#include "core/BattleState.h"
#include "core/Enemy.h"

namespace sbire {
namespace {

// 灰烬狼：攻击 7 → 攻击 7 → 防御 6。
// 状态依赖：玩家护盾 ≥ 6 时，把下一次攻击改成伤害更高的「破甲」。
class AshWolf final : public Enemy {
public:
    AshWolf(std::string actorId, int hpBonus, int strengthBonus)
        : Enemy(std::move(actorId), "灰烬狼", 44 + hpBonus) {
        if (strengthBonus > 0) {
            addStatus(StatusType::Strength, strengthBonus);
        }
    }

    void planIntent(const BattleState& state) override {
        Intent intent;
        const int phase = intentIndex() % 3;
        if (phase == 2) {
            intent.kind = IntentKind::Defend;
            intent.block = 6;
            intent.label = "蜷缩";
        } else {
            intent.kind = IntentKind::Attack;
            intent.damage = 7;
            intent.label = "撕咬";
        }

        if (state.player().block() >= 6) {
            intent.kind = IntentKind::Attack;
            intent.damage = 9;
            intent.hits = 1;
            intent.block = 0;
            intent.label = "破甲";
        }
        setIntent(intent);
    }
};

// 腐化藤蔓：喷毒 3 → 鞭打 6 → 鞭打 6。
// 状态依赖：生命低于 50% 且轮到喷毒时，改为「再生」（治疗 + 护盾）。
class CorruptVine final : public Enemy {
public:
    CorruptVine(std::string actorId, int hpBonus, int strengthBonus)
        : Enemy(std::move(actorId), "腐化藤蔓", 52 + hpBonus) {
        if (strengthBonus > 0) {
            addStatus(StatusType::Strength, strengthBonus);
        }
    }

    void planIntent(const BattleState& state) override {
        (void)state;
        Intent intent;
        const int phase = intentIndex() % 3;
        if (phase == 0) {
            intent.kind = IntentKind::Debuff;
            intent.poison = 3;
            intent.label = "喷毒";
        } else {
            intent.kind = IntentKind::Attack;
            intent.damage = 6;
            intent.label = "鞭打";
        }

        if (hp() * 2 <= maxHp() && phase == 0) {
            intent.kind = IntentKind::Heal;
            intent.heal = 8;
            intent.block = 4;
            intent.label = "再生";
        }
        setIntent(intent);
    }
};

// 余烬骑士（首领）：重斩 12 → 战意（力量 +3）→ 重斩 12 → 举盾 10。
// 状态依赖：生命低于 50% 后，攻击改为「烈焰斩」16。
class EmberKnight final : public Enemy {
public:
    EmberKnight(std::string actorId, int hpBonus, int strengthBonus)
        : Enemy(std::move(actorId), "余烬骑士", 120 + hpBonus) {
        if (strengthBonus > 0) {
            addStatus(StatusType::Strength, strengthBonus);
        }
    }

    void planIntent(const BattleState& state) override {
        (void)state;
        const int phase = intentIndex() % 4;
        const bool enraged = hp() * 2 <= maxHp();
        Intent intent;

        switch (phase) {
            case 0:
            case 2:
                intent.kind = IntentKind::Attack;
                intent.damage = enraged ? 16 : 12;
                intent.label = enraged ? "烈焰斩" : "重斩";
                break;
            case 1:
                intent.kind = IntentKind::Buff;
                intent.strength = 3;
                intent.label = "战意";
                break;
            default:
                intent.kind = IntentKind::Defend;
                intent.block = 10;
                intent.label = "举盾";
                break;
        }
        setIntent(intent);
    }
};

}  // namespace

std::unique_ptr<Enemy> createEnemy(const std::string& templateId, const std::string& actorId,
                                   int hpBonus, int strengthBonus) {
    if (templateId == "ash_wolf") {
        return std::make_unique<AshWolf>(actorId, hpBonus, strengthBonus);
    }
    if (templateId == "corrupt_vine") {
        return std::make_unique<CorruptVine>(actorId, hpBonus, strengthBonus);
    }
    if (templateId == "ember_knight") {
        return std::make_unique<EmberKnight>(actorId, hpBonus, strengthBonus);
    }
    return nullptr;
}

std::vector<std::string> normalEnemyIds() {
    return {"ash_wolf", "corrupt_vine"};
}

std::string enemyName(const std::string& id) {
    if (id == "ash_wolf") {
        return "灰烬狼";
    }
    if (id == "corrupt_vine") {
        return "腐化藤蔓";
    }
    if (id == "ember_knight") {
        return "余烬骑士";
    }
    return "未知敌人";
}

bool isKnownEnemy(const std::string& id) {
    return id == "ash_wolf" || id == "corrupt_vine" || id == "ember_knight";
}

}  // namespace sbire
