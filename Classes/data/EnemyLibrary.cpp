// =============================================================================
// 文件：Classes/data/EnemyLibrary.cpp
// 职责：敌人内容库实现。
// 说明：定义灰烬狼/腐化藤蔓/余烬骑士的 AI 与意图循环，按模板 ID + actor ID 创建敌人。
// 调用关系：Encounter 查询敌人模板，BattleBuilder 创建本场敌人，测试覆盖两条路径。
// =============================================================================

#include "data/EnemyLibrary.h"

#include <memory>
#include <string>
#include <utility>

#include "core/BattleState.h"
#include "core/Enemy.h"

namespace sbire {
namespace {

// 灰烬狼的基础循环为「撕咬」7 →「撕咬」7 →「蜷缩」获得 6 点护盾。
class AshWolf final : public Enemy {
public:
    AshWolf(std::string actorId, int hpBonus, int strengthBonus)
        : Enemy(std::move(actorId), "灰烬狼", 44 + hpBonus, -1, "ash_wolf") {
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

        // 玩家护盾至少为 6 时，用基础伤害 9 的「破甲」替换当前动作，轮到「蜷缩」时也一样。
        // 清掉原动作的护盾值。「破甲」结算伤害时仍会由玩家护盾抵扣。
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

// 腐化藤蔓的基础循环为「喷毒」3 层 →「鞭打」6 →「鞭打」6。
class CorruptVine final : public Enemy {
public:
    CorruptVine(std::string actorId, int hpBonus, int strengthBonus)
        : Enemy(std::move(actorId), "腐化藤蔓", 52 + hpBonus, -1, "corrupt_vine") {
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

        // 生命恰好一半或更低，且循环走到「喷毒」时，改为「再生」，回复 8 点生命并获得 4 点护盾。
        if (hp() * 2 <= maxHp() && phase == 0) {
            intent.kind = IntentKind::Heal;
            intent.heal = 8;
            intent.block = 4;
            intent.label = "再生";
        }
        setIntent(intent);
    }
};

// 余烬骑士的基础循环为「重斩」12 →「战意」力量 +3 →「重斩」12 →「举盾」获得 10 点护盾。
class EmberKnight final : public Enemy {
public:
    EmberKnight(std::string actorId, int hpBonus, int strengthBonus)
        : Enemy(std::move(actorId), "余烬骑士", 120 + hpBonus, -1, "ember_knight") {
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
                // 生命恰好一半或更低时，把两个攻击位置的「重斩」换成基础伤害 16 的「烈焰斩」。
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

// 敌人工厂：模板 ID 决定 AI 类，actorId 决定场上唯一身份（enemy_0/1）。
//这里注意继承关系，Enemy继承自Actor，Actor是战斗单位的基础对象，保存本场的实例 ID、生命、护盾和状态层数。
//而ash_wolf、corrupt_vine、ember_knight都是继承自Enemy的具体敌人类，分别实现了planIntent方法，定义了它们的AI行为和意图循环。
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

// 普通敌人模板列表；Encounter 用它登记单敌人候选并校验固定组合。
std::vector<std::string> normalEnemyIds() {
    return {"ash_wolf", "corrupt_vine"};
}

// 模板 ID → 显示名；日志/地图/遭遇名使用。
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
