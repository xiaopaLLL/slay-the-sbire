#pragma once

#include <memory>
#include <string>

namespace sbire {

class Card;  // 单步结算结果会带回本次结算的卡牌。

// BattleState 保存当前阶段，BattleEngine 决定何时写入新阶段。
enum class BattlePhase {
    BattleStart,  // 战斗状态刚构造时的初始阶段。
    PlayerTurn,   // 玩家操作和出牌结算所在的阶段，也包含等待队列清空的时间。
    EnemyTurn,    // 先做玩家回合的收尾，再处理敌人行动和中毒。
    Victory,      // 引擎判定敌人全部倒下。
    Defeat,       // 引擎判定玩家倒下。
};

enum class CardType {  // 卡牌分类，供界面显示和遗物等逻辑查询。
    Attack,
    Skill,
    Power,
};

enum class TargetType {  // 卡牌声明的目标范围，具体效果在 apply() 中结算。
    Self,
    Enemy,  // 引擎校验传入的敌人实例 ID，界面也用它判断是否要选敌人。
    AllEnemies,
    AllAllies,
    None,
};

enum class StatusType {  // Actor 用状态类型记录各自的层数。
    Poison,              // 在对应的中毒结算时点扣血并衰减层数。
    Strength,            // 作为攻击伤害的加成。
};

enum class CharacterId {  // 角色定义的 ID，随整局进度传入战斗。
    LanternKeeper,       // 守灯人。从第二轮开始，玩家回合开头保留一半护盾。
    AshDancer,           // 灰烬舞者。每打出第 3 张牌，对所有敌人造成额外伤害。
};

enum class IntentKind {  // 敌人规划动作时填写，决定引擎结算哪一类行动。
    Attack,
    Defend,
    Buff,
    Debuff,
    AttackDefend,
    Heal,
    Unknown,  // 尚未指定意图时的默认类型。
};

// Effect::kind() 返回的效果类别。控制台通过 Card::hasEffect() 识别护盾牌和抽牌效果。
enum class EffectKind {
    Damage,
    Block,
    Poison,
    Heal,
    Detonate,
    Draw,
};

// 遗物的时机标记，也是引擎选择遗物回调时使用的枚举。
enum class RelicTrigger {
    BattleStart,  // 开战，首次抽牌前。
    CardPlayed,   // 卡牌效果执行后，这张牌进入弃牌堆前。
    TurnEnd,      // 弃掉剩余手牌后，玩家中毒结算前。
    Passive,      // 标记被动遗物，由对应规则处理。
};

// Enemy 规划并保存这份动作数据，界面读取预览，引擎在敌方阶段按它结算。
struct Intent {
    IntentKind kind = IntentKind::Unknown;  // 动作类型，决定本次使用哪些数值。
    int damage = 0;                         // 单段基础伤害，力量由调用方提供。
    int hits = 1;                           // 攻击段数。
    int block = 0;                          // 敌人获得的护盾值。
    int poison = 0;                         // 施加给玩家的中毒层数。
    int strength = 0;                       // 敌人获得的力量层数。
    int heal = 0;                           // 敌人计划恢复的生命值。
    std::string label;                      // 动作名称，例如「撕咬」。
    // 每段加上当前力量后乘以攻击段数。这个值用于预览，护盾由实际伤害结算处理。
    int totalDamage(int strengthBonus = 0) const {
        const int perHit = damage + strengthBonus;
        return perHit > 0 ? perHit * hits : 0;
    }
    // 按动作类型生成显示文字，供战斗界面和控制台使用。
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

struct CommandResult {  // playCard() 与 endTurn() 的请求回执。
    bool ok = false;     // 出牌已入队或结束回合请求已受理时为 true。
    std::string reason;  // 拒绝原因，成功回执中为空。
    // 构造已受理的回执。
    static CommandResult success() {
        return {true, {}};
    }
    static CommandResult fail(std::string why) {  // 保留失败原因供调用方显示。
        return {false, std::move(why)};
    }
};

// Engine 在玩家回合开始时恢复能量并发起抽牌，Deck 在抽牌时检查手牌上限。
constexpr int kEnergyPerTurn = 3;  // 回合开始时将能量设置为这个值。
constexpr int kCardsPerTurn = 5;   // 回合开始时尝试抽取的张数。
constexpr int kMaxHandSize = 10;   // 抽牌时允许的手牌张数上限。

// BattleEngine::queueState() 根据待结算牌和结束回合请求得出的状态。
enum class CardPlayQueueState {
    Idle,            // 尚未开战或没有待处理操作。
    Resolving,       // 队列里有牌，且尚未登记结束回合请求。
    PendingEndTurn,  // 已登记结束回合请求，优先于有牌时的 Resolving。
};

// resolveNextCard() 完成一步后交给调用方的结果，可以同时报告结算和战斗结束。
struct CardPlayStepResult {
    bool resolved = false;          // 本次调用实际结算了一张牌。
    std::shared_ptr<Card> card;     // 本次结算的卡牌，便于界面继续展示。
    std::string targetId;           // 本次传给牌效的目标 ID，可能经过改选。
    bool endTurnExecuted = false;   // 本次执行了之前登记的结束回合请求。
    bool battleEnded = false;       // 这一步返回时战斗处于胜利或失败阶段。
    int cancelledCount = 0;         // 战斗结束时被取消的待结算记录数。
};

}  // namespace sbire
