#pragma once

#include <memory>
#include <string>

namespace sbire {

class Card;

// 战斗阶段状态机：BattleStart → PlayerTurn → EnemyTurn → Victory / Defeat。
enum class BattlePhase {
    BattleStart,
    PlayerTurn,
    EnemyTurn,
    Victory,
    Defeat,
};

enum class CardType {
    Attack,
    Skill,
    Power,
};

enum class TargetType {
    Self,
    Enemy,
    AllEnemies,
    AllAllies,
    None,
};

enum class StatusType {
    Poison,
    Strength,
};

enum class CharacterId {
    LanternKeeper,  // 守灯人：回合开始保留一半护盾
};

enum class IntentKind {
    Attack,
    Defend,
    Buff,
    Debuff,
    AttackDefend,
    Heal,
    Unknown,
};

// 卡牌效果的“种类”，只用于遗物/UI 做组合判断（例如“毒瓶”检查技能牌）。
enum class EffectKind {
    Damage,
    Block,
    Poison,
    Heal,
    Detonate,
    Draw,
};

// 遗物触发时机。至少覆盖战斗开始 / 出牌 / 回合结束三类。
enum class RelicTrigger {
    BattleStart,
    CardPlayed,
    TurnEnd,
    Passive,
};

// 敌人意图：玩家在行动前就能看到“下一步做什么、数值多少”。
struct Intent {
    IntentKind kind = IntentKind::Unknown;
    int damage = 0;  // 每次攻击的基础伤害（不含力量）
    int hits = 1;
    int block = 0;
    int poison = 0;
    int strength = 0;
    int heal = 0;
    std::string label;

    int totalDamage(int strengthBonus = 0) const {
        const int perHit = damage + strengthBonus;
        return perHit > 0 ? perHit * hits : 0;
    }

    std::string describe(int strengthBonus = 0) const {
        switch (kind) {
            case IntentKind::Attack:
                return "攻击 " + std::to_string(totalDamage(strengthBonus)) +
                       (hits > 1 ? "（" + std::to_string(hits) + " 段）" : "");
            case IntentKind::Defend:
                return "获得 " + std::to_string(block) + " 护盾";
            case IntentKind::Buff:
                return "强化：力量 +" + std::to_string(strength);
            case IntentKind::Debuff:
                return "施加 " + std::to_string(poison) + " 层中毒";
            case IntentKind::AttackDefend:
                return "攻击 " + std::to_string(totalDamage(strengthBonus)) + " 并获得 " +
                       std::to_string(block) + " 护盾";
            case IntentKind::Heal:
                return "恢复 " + std::to_string(heal) + " 生命" +
                       (block > 0 ? "并获得 " + std::to_string(block) + " 护盾" : "");
            case IntentKind::Unknown:
                break;
        }
        return "未知";
    }
};

struct CommandResult {
    bool ok = false;
    std::string reason;

    static CommandResult success() {
        return {true, {}};
    }
    static CommandResult fail(std::string why) {
        return {false, std::move(why)};
    }
};

// 规则常量：集中放在这里，避免 UI / 测试 / 控制台各写一份。
constexpr int kEnergyPerTurn = 3;
constexpr int kCardsPerTurn = 5;
constexpr int kMaxHandSize = 10;

// 待结算队列状态：用于表现层与测试区分空闲、结算中与挂起结束回合。
enum class CardPlayQueueState {
    Idle,
    Resolving,
    PendingEndTurn,
};

// 单步推进待结算队列（BattleEngine::resolveNextCard）的返回结果。
struct CardPlayStepResult {
    bool resolved = false;
    std::shared_ptr<Card> card;
    std::string targetId;
    bool endTurnExecuted = false;
    bool battleEnded = false;
    int cancelledCount = 0;
};

}  // namespace sbire
