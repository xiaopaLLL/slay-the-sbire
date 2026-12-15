// =============================================================================
// 文件：Classes/data/EnemyLibrary.cpp
// 职责：敌人内容库实现。
// 说明：定义灰烬狼/腐化藤蔓/余烬骑士的 AI 与意图循环，按模板 ID + actor ID 创建敌人。
// 调用关系：Encounter 查询敌人模板，BattleBuilder 创建本场敌人，测试覆盖两条路径。
// =============================================================================

#include "data/EnemyLibrary.h"

#include <algorithm>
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

// 烬猎犬：多段攻击型普通怪。玩家护盾高时会改用破盾连击。
class CinderHound final : public Enemy {
public:
    CinderHound(std::string actorId, int hpBonus, int strengthBonus)
        : Enemy(std::move(actorId), "烬猎犬", 38 + hpBonus, -1, "cinder_hound") {
        if (strengthBonus > 0) {
            addStatus(StatusType::Strength, strengthBonus);
        }
    }

    void planIntent(const BattleState& state) override {
        Intent intent;
        const int phase = intentIndex() % 3;
        const bool enraged = hp() * 2 <= maxHp();

        if (phase == 0) {
            intent.kind = IntentKind::Attack;
            intent.damage = 4;
            intent.hits = 2;
            intent.label = "撕咬";
        } else if (phase == 1) {
            intent.kind = IntentKind::Attack;
            intent.damage = 7;
            intent.label = "扑击";
        } else if (enraged) {
            intent.kind = IntentKind::Attack;
            intent.damage = 5;
            intent.hits = 2;
            intent.label = "狂吠";
        } else {
            intent.kind = IntentKind::Defend;
            intent.block = 4;
            intent.label = "低吼";
        }

        if (!enraged && state.player().block() >= 8) {
            intent.kind = IntentKind::Attack;
            intent.damage = 5;
            intent.hits = 2;
            intent.block = 0;
            intent.label = "破盾";
        }
        setIntent(intent);
    }
};

// 灰蛾：中毒与护盾交替，半血后毒量提升。
class AshMoth final : public Enemy {
public:
    AshMoth(std::string actorId, int hpBonus, int strengthBonus)
        : Enemy(std::move(actorId), "灰蛾", 34 + hpBonus, -1, "ash_moth") {
        if (strengthBonus > 0) {
            addStatus(StatusType::Strength, strengthBonus);
        }
    }

    void planIntent(const BattleState& state) override {
        Intent intent;
        const int phase = intentIndex() % 3;
        const bool enraged = hp() * 2 <= maxHp();

        if (phase == 0) {
            intent.kind = IntentKind::Debuff;
            intent.poison = enraged ? 4 : 2;
            intent.label = enraged ? "爆粉" : "磷粉";
        } else if (phase == 1) {
            intent.kind = IntentKind::Defend;
            intent.block = 6;
            intent.label = "振翅";
        } else {
            intent.kind = IntentKind::Attack;
            intent.damage = 5;
            intent.label = "叮咬";
        }

        if (phase == 2 && state.player().status(StatusType::Poison) >= 4) {
            intent.kind = IntentKind::Defend;
            intent.block = 6;
            intent.damage = 0;
            intent.label = "振翅";
        }
        setIntent(intent);
    }
};

// 熔渣哨兵：高护盾、低攻击，逼迫玩家寻找爆发窗口。
class SlagSentinel final : public Enemy {
public:
    SlagSentinel(std::string actorId, int hpBonus, int strengthBonus)
        : Enemy(std::move(actorId), "熔渣哨兵", 58 + hpBonus, -1, "slag_sentinel") {
        if (strengthBonus > 0) {
            addStatus(StatusType::Strength, strengthBonus);
        }
    }

    void planIntent(const BattleState& state) override {
        Intent intent;
        const int phase = intentIndex() % 4;

        switch (phase) {
            case 0:
            case 3:
                intent.kind = IntentKind::Defend;
                intent.block = 12;
                intent.label = "铸壁";
                break;
            case 1:
                intent.kind = IntentKind::Attack;
                intent.damage = state.player().block() >= 10 ? 11 : 9;
                intent.label = state.player().block() >= 10 ? "碎盾" : "重锤";
                break;
            default:
                intent.kind = IntentKind::AttackDefend;
                intent.damage = 7;
                intent.block = 6;
                intent.label = "熔火";
                break;
        }
        setIntent(intent);
    }
};

// 余烬司炉：叠力量型精英，越拖越危险。
class EmberStoker final : public Enemy {
public:
    EmberStoker(std::string actorId, int hpBonus, int strengthBonus)
        : Enemy(std::move(actorId), "余烬司炉", 92 + hpBonus, -1, "ember_stoker") {
        if (strengthBonus > 0) {
            addStatus(StatusType::Strength, strengthBonus);
        }
    }

    void planIntent(const BattleState& state) override {
        (void)state;
        Intent intent;
        const int phase = intentIndex() % 3;
        const bool enraged = hp() * 2 <= maxHp();

        if (phase == 0) {
            intent.kind = IntentKind::Buff;
            intent.strength = enraged ? 3 : 2;
            intent.label = enraged ? "过燃" : "鼓风";
        } else if (phase == 1) {
            intent.kind = IntentKind::Attack;
            intent.damage = enraged ? 8 : 6;
            intent.label = enraged ? "爆燃" : "火星";
        } else {
            intent.kind = IntentKind::Attack;
            intent.damage = enraged ? 12 : 10;
            intent.label = "炉火";
        }
        setIntent(intent);
    }
};

// 锁链忏悔者：自愈与高伤交替，考验持续输出。
class ChainPenitent final : public Enemy {
public:
    ChainPenitent(std::string actorId, int hpBonus, int strengthBonus)
        : Enemy(std::move(actorId), "锁链忏悔者", 105 + hpBonus, -1, "chain_penitent") {
        if (strengthBonus > 0) {
            addStatus(StatusType::Strength, strengthBonus);
        }
    }

    void planIntent(const BattleState& state) override {
        (void)state;
        Intent intent;
        const int phase = intentIndex() % 4;
        const bool desperate = hp() * 10 <= maxHp() * 4;

        switch (phase) {
            case 0:
                intent.kind = IntentKind::Attack;
                intent.damage = 11;
                intent.label = "鞭笞";
                break;
            case 1:
                intent.kind = IntentKind::Heal;
                intent.heal = desperate ? 12 : 8;
                intent.block = desperate ? 8 : 6;
                intent.label = desperate ? "苦修" : "祷告";
                break;
            case 2:
                intent.kind = IntentKind::Attack;
                intent.damage = 5;
                intent.hits = 2;
                intent.label = "锁链";
                break;
            default:
                intent.kind = IntentKind::Debuff;
                intent.poison = 3;
                intent.label = "赎罪";
                break;
        }
        setIntent(intent);
    }
};

// 镜影幽魂：根据玩家护盾反击，惩罚无脑叠甲。
class MirrorWraith final : public Enemy {
public:
    MirrorWraith(std::string actorId, int hpBonus, int strengthBonus)
        : Enemy(std::move(actorId), "镜影幽魂", 84 + hpBonus, -1, "mirror_wraith") {
        if (strengthBonus > 0) {
            addStatus(StatusType::Strength, strengthBonus);
        }
    }

    void planIntent(const BattleState& state) override {
        Intent intent;
        const int phase = intentIndex() % 4;
        const bool enraged = hp() * 2 <= maxHp();

        switch (phase) {
            case 0:
                intent.kind = IntentKind::Defend;
                intent.block = 10;
                intent.label = "镜面";
                break;
            case 1:
                intent.kind = IntentKind::Attack;
                intent.damage = 7;
                intent.hits = 2;
                intent.label = "碎镜";
                break;
            case 2:
                intent.kind = IntentKind::Attack;
                intent.damage = std::max(6, state.player().block());
                intent.label = "反照";
                break;
            default:
                intent.kind = IntentKind::Debuff;
                intent.poison = enraged ? 5 : 3;
                intent.label = enraged ? "悲鸣" : "低语";
                break;
        }

        if ((phase == 0 || phase == 1) && state.player().block() >= 10) {
            intent.kind = IntentKind::Attack;
            intent.damage = std::max(6, state.player().block());
            intent.hits = 1;
            intent.block = 0;
            intent.label = "反照";
        }
        setIntent(intent);
    }
};

// 噬灯者：三阶段 Boss，按血量切换意图循环。
class LampEater final : public Enemy {
public:
    LampEater(std::string actorId, int hpBonus, int strengthBonus)
        : Enemy(std::move(actorId), "噬灯者", 155 + hpBonus, -1, "lamp_eater") {
        if (strengthBonus > 0) {
            addStatus(StatusType::Strength, strengthBonus);
        }
    }

    void planIntent(const BattleState& state) override {
        (void)state;
        Intent intent;
        const int phase = intentIndex() % 4;
        const int percent = hp() * 100 / std::max(1, maxHp());

        if (percent > 60) {
            switch (phase) {
                case 0:
                    intent.kind = IntentKind::Attack;
                    intent.damage = 8;
                    intent.hits = 2;
                    intent.label = "熄灯";
                    break;
                case 1:
                    intent.kind = IntentKind::Debuff;
                    intent.poison = 4;
                    intent.label = "灰烬雨";
                    break;
                case 2:
                    intent.kind = IntentKind::Buff;
                    intent.strength = 2;
                    intent.label = "重燃";
                    break;
                default:
                    intent.kind = IntentKind::AttackDefend;
                    intent.damage = 12;
                    intent.block = 8;
                    intent.label = "吞噬";
                    break;
            }
        } else if (percent > 30) {
            switch (phase) {
                case 0:
                    intent.kind = IntentKind::Attack;
                    intent.damage = 10;
                    intent.hits = 2;
                    intent.label = "熄灯";
                    break;
                case 1:
                    intent.kind = IntentKind::AttackDefend;
                    intent.damage = 14;
                    intent.block = 10;
                    intent.label = "吞噬";
                    break;
                case 2:
                    intent.kind = IntentKind::Debuff;
                    intent.poison = 5;
                    intent.label = "灰烬雨";
                    break;
                default:
                    intent.kind = IntentKind::Attack;
                    intent.damage = 16;
                    intent.label = "终焉";
                    break;
            }
        } else {
            switch (phase) {
                case 0:
                    intent.kind = IntentKind::Attack;
                    intent.damage = 12;
                    intent.hits = 2;
                    intent.label = "熄灯";
                    break;
                case 1:
                    intent.kind = IntentKind::Attack;
                    intent.damage = 18;
                    intent.label = "终焉";
                    break;
                case 2:
                    intent.kind = IntentKind::Debuff;
                    intent.poison = 6;
                    intent.label = "灰烬雨";
                    break;
                default:
                    intent.kind = IntentKind::Attack;
                    intent.damage = 18;
                    intent.label = "终焉";
                    break;
            }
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
    if (templateId == "cinder_hound") {
        return std::make_unique<CinderHound>(actorId, hpBonus, strengthBonus);
    }
    if (templateId == "ash_moth") {
        return std::make_unique<AshMoth>(actorId, hpBonus, strengthBonus);
    }
    if (templateId == "slag_sentinel") {
        return std::make_unique<SlagSentinel>(actorId, hpBonus, strengthBonus);
    }
    if (templateId == "ember_stoker") {
        return std::make_unique<EmberStoker>(actorId, hpBonus, strengthBonus);
    }
    if (templateId == "chain_penitent") {
        return std::make_unique<ChainPenitent>(actorId, hpBonus, strengthBonus);
    }
    if (templateId == "mirror_wraith") {
        return std::make_unique<MirrorWraith>(actorId, hpBonus, strengthBonus);
    }
    if (templateId == "lamp_eater") {
        return std::make_unique<LampEater>(actorId, hpBonus, strengthBonus);
    }
    return nullptr;
}

// 普通敌人模板列表；Encounter 用它登记单敌人候选并校验固定组合。
std::vector<std::string> normalEnemyIds() {
    return {"ash_wolf", "corrupt_vine", "cinder_hound", "ash_moth", "slag_sentinel"};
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
    if (id == "cinder_hound") {
        return "烬猎犬";
    }
    if (id == "ash_moth") {
        return "灰蛾";
    }
    if (id == "slag_sentinel") {
        return "熔渣哨兵";
    }
    if (id == "ember_stoker") {
        return "余烬司炉";
    }
    if (id == "chain_penitent") {
        return "锁链忏悔者";
    }
    if (id == "mirror_wraith") {
        return "镜影幽魂";
    }
    if (id == "lamp_eater") {
        return "噬灯者";
    }
    return "未知敌人";
}

bool isKnownEnemy(const std::string& id) {
    return id == "ash_wolf" || id == "corrupt_vine" || id == "ember_knight" ||
           id == "cinder_hound" || id == "ash_moth" || id == "slag_sentinel" ||
           id == "ember_stoker" || id == "chain_penitent" || id == "mirror_wraith" ||
           id == "lamp_eater";
}

}  // namespace sbire
