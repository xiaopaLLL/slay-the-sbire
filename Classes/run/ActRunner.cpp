// 控制台入口。会话负责整局规则，ActRunner 把每个阶段翻译为输入提示或自动操作。
#include "run/ActRunner.h"

#include <algorithm>
#include <iostream>
#include <string>

#include "core/BattleEngine.h"
#include "data/CardLibrary.h"
#include "data/CharacterLibrary.h"
#include "data/RelicLibrary.h"

namespace sbire {

// 使用自己的会话，保留控制台遗物最多二选一和固定种子复现的能力。
ActRunner::ActRunner(std::istream& in, std::ostream& out, bool autoPlay, std::uint32_t seed,
                     CharacterId character)
    : in_(in), out_(out), autoPlay_(autoPlay), session_(character, seed, RelicOffer::ChooseFromTwo) {}

// 每次只提交当前阶段允许的操作。奖励、房间和终局的先后顺序由会话决定。
bool ActRunner::run() {
    const auto& character = characterDef(session_.run().character());

    out_ << "========================================\n";
    out_ << " slay-the-sbire · 第一层：灰烬回廊\n";
    out_ << " 角色：" << character.name << "（" << character.mechanicName << "）\n";
    out_ << " 机制：" << character.mechanicText << "\n";
    out_ << " 目标：沿分支路线击败首领「余烬骑士」\n";
    out_ << "========================================\n\n";

    while (true) {
        switch (session_.phase()) {
            case RunPhase::Map:
                if (!chooseNode()) {
                    return false;
                }
                break;
            case RunPhase::Battle:
                if (!runBattle()) {
                    out_ << "[错误] 战斗未正常结算，本局中止。\n";
                    return false;
                }
                break;
            case RunPhase::Rest: {
                // 控制台保留自动休息，满血时仍要结束房间。
                const int healed = session_.restHealAmount();
                if (!session_.rest()) {
                    return false;
                }
                out_ << "营火：恢复 " << healed << " 点生命，当前 " << session_.run().hp()
                     << "/" << session_.run().maxHp() << "\n";
                break;
            }
            case RunPhase::Reward:
                if (!offerCardReward()) {
                    return false;
                }
                break;
            case RunPhase::Treasure:
            case RunPhase::RelicReward:
                if (!offerRelicReward(session_.phase() == RunPhase::Treasure ? "宝箱" : "精英")) {
                    return false;
                }
                break;
            case RunPhase::Victory:
                printVictory();
                return true;
            case RunPhase::Defeat:
                out_ << "\n[失败] " << session_.encounter().name << " 击败了你。\n本次挑战结束。\n";
                return false;
        }
    }
}

// 列表序号从 1 开始，真正传给会话的是节点 ID。自动模式仍然走首项。
bool ActRunner::chooseNode() {
    const auto options = session_.map().available();
    if (options.empty()) {
        out_ << "\n[错误] 地图没有可前进的节点。\n";
        return false;
    }
    printMap();
    int index = 0;
    if (!autoPlay_) {
        out_ << "选择路线 1-" << options.size() << " > ";
        index = readChoice(1, static_cast<int>(options.size())) - 1;
        if (in_.eof()) {
            out_ << "\n输入结束，本局放弃。\n";
            return false;
        }
    }

    // 进房失败时没有可用的新战况，禁止继续读取引擎。
    if (!session_.enterNode(options[static_cast<std::size_t>(index)])) {
        out_ << "[错误] 无法进入节点，请检查路线和战斗配置。\n";
        return false;
    }
    out_ << "\n>>> 进入 " << RunMap::nodeTypeName(session_.currentNodeType()) << " 节点\n";
    return true;
}

// 最终统计只读会话中已写回的进度。
void ActRunner::printVictory() const {
    const auto& run = session_.run();
    const auto& character = characterDef(run.character());
    out_ << "\n========================================\n";
    out_ << " 通关！你击败了余烬骑士。\n";
    out_ << " 角色：" << character.name << "   战斗胜利 " << run.battlesWon()
         << " 场   新增卡牌 " << run.cardsAdded() << " 张\n";
    out_ << " 遗物：" << run.relics().size() << " 件\n";
    for (const auto& id : run.relics()) {
        // 函数调用：RelicLibrary::relicName() 把 ID 转成显示名。
        out_ << "   - " << relicName(id) << "\n";
    }
    out_ << " 最终牌组（" << run.deck().size() << " 张）：\n";
    for (const auto& id : run.deck()) {
        // 函数调用：CardLibrary::create() 把牌种 ID 转成 Card，读取名字/费用。
        if (auto card = CardLibrary::create(id)) {
            out_ << "   - " << card->name() << "（" << card->cost() << " 费）\n";
        }
    }
    out_ << "========================================\n";
}

// 战斗已经由 enterNode 创建。这里返回是否成功结算，输赢由会话的后续阶段区分。
bool ActRunner::runBattle() {
    auto& engine = session_.battle();
    out_ << "遭遇：" << session_.encounter().name << "\n";

    int lastPrintedTurn = -1;
    int playsThisTurn = 0;
    int guard = 0;

    // 只要还在玩家回合，就持续读输入/自动决策；guard 防止异常状态死循环。
    while (engine.state().phase() == BattlePhase::PlayerTurn && guard++ < 500) {
        const auto& state = engine.state();

        // 回合切换时重置“本回合已出牌数”，自动模式打印一次战场。
        if (state.turn() != lastPrintedTurn) {
            lastPrintedTurn = state.turn();
            playsThisTurn = 0;
            if (autoPlay_) {
                printBattle();
            }
        }

        if (autoPlay_) {
            // 自动模式：每回合最多尝试 25 次出牌，避免 0 费抽牌循环。
            if (playsThisTurn >= 25) {
                engine.endTurn();
                continue;
            }

            // 函数调用：chooseAutoCard() 按“先防御、再攻击、最后其他”选一张手牌。
            const int index = chooseAutoCard();
            if (index < 0) {
                engine.endTurn();
                continue;
            }

            // 函数调用：playCard() 校验并“入队”，仅单体敌人牌需要目标。
            const auto result = engine.playCard(index, targetForCard(index));
            if (!result.ok) {
                engine.endTurn();
            } else {
                // 函数调用：flushPlayQueue() 连续结算队列中的卡牌，直到队列为空。
                engine.flushPlayQueue();
                ++playsThisTurn;
            }
            continue;
        }

        // 手动模式：打印战场、读 0..N，0 结束回合，1..N 出第 N 张。
        printBattle();
        const int handSize = state.deck().handSize();
        out_ << "选择：1-" << handSize << " 出牌，0 结束回合 > ";
        const int choice = readChoice(0, handSize);
        if (choice == 0) {
            engine.endTurn();
        } else {
            // 函数调用：playCard() 只入队；flushPlayQueue() 立即结算。
            const auto result = engine.playCard(choice - 1, targetForCard(choice - 1));
            if (!result.ok) {
                out_ << "无法出牌：" << result.reason << "\n";
            } else {
                engine.flushPlayQueue();
            }
        }
    }

    // 达到循环上限而未分胜负时中止，避免把未结算的战斗当成玩家败北。
    if (!session_.settleBattle()) {
        return false;
    }
    if (session_.phase() != RunPhase::Defeat) {
        out_ << "战斗胜利！\n\n[胜利] 当前生命：" << session_.run().hp() << "/"
             << session_.run().maxHp() << "\n";
    }
    return true;
}

// 从起点行打印到首领行，行数随地图配置变化。
// 对应 GUI MapScene 的节点/连线绘制。
void ActRunner::printMap() const {
    out_ << "\n----------------------------------------\n";
    out_ << "地图：\n";
    for (int row = 0; row <= session_.map().bossRow(); ++row) {
        out_ << "  行" << row << "：";
        for (const auto& node : session_.map().nodes()) {
            if (node.row != row) {
                continue;
            }
            out_ << "[" << node.id << "]" << RunMap::nodeTypeName(node.type);
            if (node.visited) {
                out_ << "(已过)";
            }
            out_ << "  ";
        }
        out_ << "\n";
    }

    out_ << "可选：";
    for (int id : session_.map().available()) {
        out_ << " " << describeNode(id) << " ";
    }
    out_ << "\n";
}

// 把节点 ID 转成 "[id]类型" 的显示文本。
std::string ActRunner::describeNode(int id) const {
    const MapNode& node = session_.map().node(id);
    return "[" + std::to_string(id) + "]" + RunMap::nodeTypeName(node.type);
}

// 打印一场战斗的完整快照：所有敌人、玩家、手牌、牌堆、最近日志。
// 对应 GUI BattleScene::refresh() 读取 BattleState 的部分。
void ActRunner::printBattle() const {
    const auto& state = session_.battle().state();
    out_ << "\n----------------------------------------\n";
    out_ << session_.encounter().name << "\n";

    // 多敌人：逐个打印 HP/护盾/中毒/力量/意图；死亡的敌人也保留一行。
    for (const auto& enemy : state.enemies()) {
        if (!enemy) {
            continue;
        }
        out_ << "  " << (enemy->alive() ? "" : "[倒下] ") << enemy->name() << "（"
             << enemy->id() << "）  HP " << enemy->hp() << "/" << enemy->maxHp() << "  护盾 "
             << enemy->block() << "  中毒 " << enemy->status(StatusType::Poison) << "  力量 "
             << enemy->status(StatusType::Strength) << "\n";
        if (enemy->alive()) {
            out_ << "    意图："
                 << enemy->intent().describe(enemy->status(StatusType::Strength)) << "\n";
        }
    }

    out_ << state.playerName() << "  HP " << state.player().hp() << "/" << state.player().maxHp()
         << "  护盾 " << state.player().block() << "  能量 " << state.energy() << "  中毒 "
         << state.player().status(StatusType::Poison) << "  回合 " << state.turn() << "\n";

    out_ << "手牌：";
    const auto& hand = state.deck().hand();
    if (hand.empty()) {
        out_ << "（空）";
    }
    for (int i = 0; i < static_cast<int>(hand.size()); ++i) {
        const auto& card = hand[i];
        if (!card) {
            continue;
        }
        out_ << "\n  " << (i + 1) << ". " << card->name() << "（" << card->cost() << " 费，"
             << card->typeName() << "）：" << card->description();
    }
    out_ << "\n抽牌堆 " << state.deck().drawPileSize() << "  弃牌堆 "
         << state.deck().discardPileSize() << "\n";

    const auto& log = state.log();
    const int start = std::max(0, static_cast<int>(log.size()) - 3);
    for (int i = start; i < static_cast<int>(log.size()); ++i) {
        out_ << "  · " << log[static_cast<std::size_t>(i)] << "\n";
    }
}

// 会话在结算时已固定候选。空池直接跳过，避免自动模式访问不存在的首项。
bool ActRunner::offerCardReward() {
    const auto& choices = session_.cardRewards();
    if (choices.empty()) {
        return session_.skipCardReward();
    }
    out_ << "\n[战斗奖励] 选择一张卡加入牌组：\n";
    for (int i = 0; i < static_cast<int>(choices.size()); ++i) {
        // 函数调用：CardLibrary::create() 只为打印名字/费用/描述。
        if (auto card = CardLibrary::create(choices[static_cast<std::size_t>(i)])) {
            out_ << "  " << (i + 1) << ". " << card->name() << "（" << card->cost() << " 费）："
                 << card->description() << "\n";
        }
    }
    out_ << "  0. 跳过\n";

    int pick = 1;
    if (!autoPlay_) {
        out_ << "选择 0-" << choices.size() << " > ";
        pick = readChoice(0, static_cast<int>(choices.size()));
    }

    if (pick == 0) {
        out_ << "已跳过奖励。\n";
        return session_.skipCardReward();
    }

    // 成功确认会清空候选，后续打印所需的 ID 必须先复制。
    const auto id = choices[static_cast<std::size_t>(pick - 1)];
    if (!session_.claimCard(id)) {
        return false;
    }
    if (const auto card = CardLibrary::create(id)) {
        out_ << "已加入：" << card->name() << "\n";
    }
    return true;
}

// 宝箱与精英使用相同选择方式。只有宝箱允许无候选时直接离开。
bool ActRunner::offerRelicReward(const std::string& source) {
    const auto& pool = session_.relicRewards();
    if (pool.empty()) {
        out_ << "\n[" << source << "] 没有可获得的遗物。\n";
        return session_.leaveRoom();
    }

    out_ << "\n[" << source << " 遗物] 选择一件遗物：\n";
    for (int i = 0; i < static_cast<int>(pool.size()); ++i) {
        // 函数调用：RelicLibrary::createRelic() 只为打印名字/描述。
        const auto relic = createRelic(pool[static_cast<std::size_t>(i)]);
        if (relic) {
            out_ << "  " << (i + 1) << ". " << relic->name() << "：" << relic->description()
                 << "\n";
        }
    }

    int pick = 1;
    if (!autoPlay_) {
        out_ << "选择 1-" << pool.size() << " > ";
        pick = readChoice(1, static_cast<int>(pool.size()));
    }

    // 选择由入口完成，校验候选、登记遗物和离开房间由会话一次完成。
    const auto id = pool[static_cast<std::size_t>(pick - 1)];
    if (!session_.claimRelic(id)) {
        return false;
    }
    out_ << "获得遗物：" << relicName(id) << "\n";
    return true;
}

// 读取 [min,max] 的整数；非法输入会清空缓冲区重试；EOF 时返回 min。
int ActRunner::readChoice(int min, int max) {
    while (true) {
        int value = min;
        if (!(in_ >> value)) {
            if (in_.eof()) {
                return min;
            }
            in_.clear();
            std::string rest;
            std::getline(in_, rest);
            out_ << "输入无效，请重新输入。\n> ";
            continue;
        }
        if (value >= min && value <= max) {
            return value;
        }
        out_ << "请输入 " << min << "-" << max << " 之间的数字。\n> ";
    }
}

// 自动出牌启发式：
// 1) 敌人总攻击 > 当前护盾 + 2 时，优先找护盾牌；
// 2) 没有护盾牌时，用 0 费抽牌找防御；
// 3) 否则优先攻击牌；
// 4) 最后打任意付得起的牌。
int ActRunner::chooseAutoCard() const {
    const auto& state = session_.battle().state();
    const auto& hand = state.deck().hand();

    int incoming = 0;
    for (const auto& enemy : state.enemies()) {
        if (!enemy || !enemy->alive()) {
            continue;
        }
        const Intent& intent = enemy->intent();
        const bool incomingAttack =
            intent.kind == IntentKind::Attack || intent.kind == IntentKind::AttackDefend;
        if (incomingAttack) {
            incoming += intent.totalDamage(enemy->status(StatusType::Strength));
        }
    }
    const bool needBlock = incoming > state.player().block() + 2;

    if (needBlock) {
        for (int i = 0; i < static_cast<int>(hand.size()); ++i) {
            if (hand[i] && hand[i]->cost() <= state.energy() &&
                hand[i]->hasEffect(EffectKind::Block)) {
                return i;
            }
        }
        // 没有护盾牌时，先用 0 费抽牌找防御牌。
        for (int i = 0; i < static_cast<int>(hand.size()); ++i) {
            if (hand[i] && hand[i]->cost() == 0 && hand[i]->hasEffect(EffectKind::Draw)) {
                return i;
            }
        }
    }

    for (int i = 0; i < static_cast<int>(hand.size()); ++i) {
        if (hand[i] && hand[i]->cost() <= state.energy() && hand[i]->type() == CardType::Attack) {
            return i;
        }
    }

    for (int i = 0; i < static_cast<int>(hand.size()); ++i) {
        if (hand[i] && hand[i]->cost() <= state.energy()) {
            return i;
        }
    }

    return -1;
}

// 手动和自动共用选敌规则。同血量取靠前者，自身牌与群体牌和图形版一样传空目标。
std::string ActRunner::targetForCard(int index) const {
    const auto& state = session_.battle().state();
    const auto& card = state.deck().hand()[static_cast<std::size_t>(index)];
    if (!card || card->target() != TargetType::Enemy) {
        return {};
    }
    const auto alive = state.aliveEnemies();
    if (alive.empty()) {
        return {};
    }

    const Enemy* best = alive.front();
    for (const Enemy* enemy : alive) {
        if (enemy->hp() < best->hp()) {
            best = enemy;
        }
    }
    return best->id();
}

}  // namespace sbire
