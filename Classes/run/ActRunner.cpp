// =============================================================================
// 文件：Classes/run/ActRunner.cpp
// 职责：控制台版单层流程控制器实现。
// 说明：沿 RunMap 单条直线依次处理战斗/精英/宝箱/营火/首领，战后发卡和遗物。
// 调用关系：main_console -> ActRunner -> RunMap/Encounter/BattleBuilder/
//           BattleEngine/CardLibrary/RelicLibrary。
// =============================================================================

#include "run/ActRunner.h"

#include <algorithm>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "core/BattleEngine.h"
#include "core/Card.h"
#include "data/CardLibrary.h"
#include "data/CharacterLibrary.h"
#include "data/RelicLibrary.h"
#include "run/BattleBuilder.h"
#include "run/Encounter.h"

namespace sbire {

// 构造时只做两件事：
// 1) 用种子生成 StS 式分支地图（RunMap::generate）；
// 2) 用角色初始化跨战斗状态（RunState::startNewRun）。
// 真正的流程从 run() 开始。
ActRunner::ActRunner(std::istream& in, std::ostream& out, bool autoPlay, std::uint32_t seed,
                     CharacterId character)
    : in_(in), out_(out), autoPlay_(autoPlay), rng_(seed) {
    map_ = RunMap::generate(seed);
    run_.startNewRun(character);
}

ActRunner::~ActRunner() = default;

// 控制台版的“总流程”。
// 它等价于 GUI 的 MainMenu -> MapScene -> BattleScene/RestScene/TreasureScene
// -> RewardScene -> MapScene -> ... -> ResultScene，只是用循环和终端输出实现。
bool ActRunner::run() {
    // 读取角色定义，仅用于打印标题和最终统计。
    const CharacterDef& character = characterDef(run_.character());

    out_ << "========================================\n";
    out_ << " slay-the-sbire · 第一层：灰烬回廊\n";
    out_ << " 角色：" << character.name << "（" << character.mechanicName << "）\n";
    out_ << " 机制：" << character.mechanicText << "\n";
    out_ << " 目标：沿分支路线击败首领「余烬骑士」\n";
    out_ << "========================================\n\n";

    // 主循环：只要首领还没被访问、玩家还活着，就继续走下一个节点。
    // 每次循环对应 GUI 中 MapScene 的一次节点选择。
    while (!map_.bossVisited() && run_.hp() > 0) {
        // 函数调用：RunMap::available() 返回当前唯一可进入的节点。
        const auto options = map_.available();
        if (options.empty()) {
            out_ << "\n[错误] 地图没有可前进的节点。\n";
            return false;
        }

        // 函数调用：打印地图和当前可选节点。
        printMap();

        int index = 0;
        if (!autoPlay_) {
            // 函数调用：readChoice() 读取玩家输入；自动模式默认选第一个。
            out_ << "选择路线 1-" << options.size() << " > ";
            index = readChoice(1, static_cast<int>(options.size())) - 1;
            if (in_.eof()) {
                out_ << "\n输入结束，本局放弃。\n";
                return false;
            }
        }

        // 函数调用：RunMap::node() 取节点数据，RunMap::enter() 标记已访问并移动当前节点。
        const int nodeId = options[static_cast<std::size_t>(index)];
        const MapNode& node = map_.node(nodeId);
        map_.enter(nodeId);

        out_ << "\n>>> 进入 " << RunMap::nodeTypeName(node.type) << " 节点\n";

        // 起点只是地图入口，不触发战斗/奖励；进入后继续选择第一层分支。
        if (node.type == NodeType::Start) {
            continue;
        }

        // 场景分支 1：营火。对应 GUI 的 RestScene。
        // 函数调用：RunState::heal() 恢复 30% 最大生命。
        if (node.type == NodeType::Rest) {
            const int healed = std::max(1, run_.maxHp() * 3 / 10);
            run_.heal(healed);
            out_ << "营火：恢复 " << healed << " 点生命，当前 " << run_.hp() << "/" << run_.maxHp()
                 << "\n";
            continue;
        }

        // 场景分支 2：宝箱。对应 GUI 的 TreasureScene。
        // 函数调用：offerRelicReward() 抽取未拥有遗物并让玩家选择。
        if (node.type == NodeType::Treasure) {
            offerRelicReward("宝箱");
            continue;
        }

        // 场景分支 3：战斗/精英/首领。对应 GUI 的 BattleScene。
        // 函数调用：rollEncounter() 按节点类型生成 1~2 个敌人。
        const Encounter encounter = rollEncounter(node.type, rng_);
        out_ << "遭遇：" << encounter.name << "\n";

        // 函数调用：runBattle() 创建 BattleEngine、组装 BattleSetup、跑完整场战斗。
        if (!runBattle(encounter)) {
            out_ << "\n[失败] " << encounter.name << " 击败了你。\n";
            out_ << "本次挑战结束。\n";
            return false;
        }

        // 战斗胜利：把战斗内 HP 同步回 RunState，并记录胜场。
        // 对应 GUI 中 GameSession::syncBattleHp()/recordBattleWin()。
        run_.setHp(engine_->state().player().hp());
        run_.recordBattleWon();
        out_ << "\n[胜利] 当前生命：" << run_.hp() << "/" << run_.maxHp() << "\n";

        // 场景分支 4：首领胜利 -> 通关结算（GUI 为 ResultScene(true)）。
        if (node.type == NodeType::Boss) {
            out_ << "\n========================================\n";
            out_ << " 通关！你击败了余烬骑士。\n";
            out_ << " 角色：" << character.name << "   战斗胜利 " << run_.battlesWon()
                 << " 场   新增卡牌 " << run_.cardsAdded() << " 张\n";
            out_ << " 遗物：" << run_.relics().size() << " 件\n";
            for (const auto& id : run_.relics()) {
                // 函数调用：RelicLibrary::relicName() 把 ID 转成显示名。
                out_ << "   - " << relicName(id) << "\n";
            }
            out_ << " 最终牌组（" << run_.deck().size() << " 张）：\n";
            for (const auto& id : run_.deck()) {
                // 函数调用：CardLibrary::create() 把牌种 ID 转成 Card，读取名字/费用。
                if (auto card = CardLibrary::create(id)) {
                    out_ << "   - " << card->name() << "（" << card->cost() << " 费）\n";
                }
            }
            out_ << "========================================\n";
            return true;
        }

        // 场景分支 5：普通/精英胜利 -> 战后三选一（GUI 为 RewardScene）。
        // 函数调用：offerCardReward() 从角色奖励池抽 3 张，选 1 张写入 RunState。
        offerCardReward();

        // 精英额外奖励遗物（GUI 中 RewardScene 的 grantEliteRelic）。
        if (node.type == NodeType::Elite) {
            offerRelicReward("精英");
        }
    }

    out_ << "\n[失败] 本层挑战结束。\n";
    return false;
}

// 一场战斗的控制台驱动。
// 关键：BattleEngine::playCard() 现在只“入队”，不会立即结算；
// 必须调用 flushPlayQueue()（或 resolveNextCard() 逐张）才会真正执行效果。
bool ActRunner::runBattle(const Encounter& encounter) {
    // 函数调用：创建一场新的 BattleEngine；上一场战斗的引擎在这里被替换。
    engine_ = std::make_unique<BattleEngine>();

    // 函数调用：BattleBuilder 把 RunState + Encounter 组装成 BattleSetup；
    // rng_.nextInt() 为这场战斗生成可复现的洗牌种子。
    engine_->start(makeBattleSetup(run_, encounter, rng_.nextInt(1, 1000000)));

    int lastPrintedTurn = -1;
    int playsThisTurn = 0;
    int guard = 0;

    // 只要还在玩家回合，就持续读输入/自动决策；guard 防止异常状态死循环。
    while (engine_->state().phase() == BattlePhase::PlayerTurn && guard++ < 500) {
        const auto& state = engine_->state();

        // 回合切换时重置“本回合已出牌数”，自动模式打印一次战场。
        if (state.turn() != lastPrintedTurn) {
            lastPrintedTurn = state.turn();
            playsThisTurn = 0;
            if (autoPlay_) {
                printBattle(encounter);
            }
        }

        if (autoPlay_) {
            // 自动模式：每回合最多尝试 25 次出牌，避免 0 费抽牌循环。
            if (playsThisTurn >= 25) {
                engine_->endTurn();
                continue;
            }

            // 函数调用：chooseAutoCard() 按“先防御、再攻击、最后其他”选一张手牌。
            const int index = chooseAutoCard();
            if (index < 0) {
                engine_->endTurn();
                continue;
            }

            // 函数调用：playCard() 校验并“入队”，target 取当前血量最低的存活敌人。
            const auto result = engine_->playCard(index, firstAliveEnemyId());
            if (!result.ok) {
                engine_->endTurn();
            } else {
                // 函数调用：flushPlayQueue() 连续结算队列中的卡牌，直到队列为空。
                engine_->flushPlayQueue();
                ++playsThisTurn;
            }
            continue;
        }

        // 手动模式：打印战场、读 0..N，0 结束回合，1..N 出第 N 张。
        printBattle(encounter);
        const int handSize = state.deck().handSize();
        out_ << "选择：1-" << handSize << " 出牌，0 结束回合 > ";
        const int choice = readChoice(0, handSize);
        if (choice == 0) {
            engine_->endTurn();
        } else {
            // 函数调用：playCard() 只入队；flushPlayQueue() 立即结算。
            const auto result = engine_->playCard(choice - 1, firstAliveEnemyId());
            if (!result.ok) {
                out_ << "无法出牌：" << result.reason << "\n";
            } else {
                engine_->flushPlayQueue();
            }
        }
    }

    // 战斗结束：Victory 返回 true，Defeat 返回 false。
    if (engine_->state().phase() == BattlePhase::Victory) {
        out_ << "战斗胜利！\n";
        return true;
    }
    return false;
}

// 打印 5 行地图、已访问标记和当前可选节点。
// 对应 GUI MapScene 的节点/连线绘制。
void ActRunner::printMap() const {
    out_ << "\n----------------------------------------\n";
    out_ << "地图：\n";
    for (int row = 0; row <= map_.bossRow(); ++row) {
        out_ << "  行" << row << "：";
        for (const auto& node : map_.nodes()) {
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
    for (int id : map_.available()) {
        out_ << " " << describeNode(id) << " ";
    }
    out_ << "\n";
}

// 把节点 ID 转成 "[id]类型" 的显示文本。
std::string ActRunner::describeNode(int id) const {
    const MapNode& node = map_.node(id);
    return "[" + std::to_string(id) + "]" + RunMap::nodeTypeName(node.type);
}

// 打印一场战斗的完整快照：所有敌人、玩家、手牌、牌堆、最近日志。
// 对应 GUI BattleScene::refresh() 读取 BattleState 的部分。
void ActRunner::printBattle(const Encounter& encounter) const {
    const auto& state = engine_->state();
    out_ << "\n----------------------------------------\n";
    out_ << encounter.name << "\n";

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

// 战后三选一：从当前角色的奖励池抽 3 张不重复卡牌，选 1 张写入 RunState。
// 对应 GUI RewardScene 的 3 个 CardWidget + 跳过按钮。
void ActRunner::offerCardReward() {
    // 函数调用：CardLibrary::rewardChoices() 内部用 Rng 洗牌并截取 3 张。
    const auto choices = CardLibrary::rewardChoices(rng_, run_.character(), 3);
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

    if (pick > 0) {
        // 函数调用：RunState::addCard() 校验卡牌 ID 并写入跨战斗牌组。
        const std::string& id = choices[static_cast<std::size_t>(pick - 1)];
        if (run_.addCard(id)) {
            const auto card = CardLibrary::create(id);
            out_ << "已加入：" << (card ? card->name() : id) << "\n";
        }
    } else {
        out_ << "已跳过奖励。\n";
    }
}

// 遗物奖励：从“尚未拥有”的遗物池随机取最多 2 件让玩家选 1 件。
// 对应 GUI RewardScene 的精英遗物、TreasureScene 的宝箱遗物。
void ActRunner::offerRelicReward(const std::string& source) {
    std::vector<std::string> pool;
    for (const auto& id : allRelicIds()) {
        // 函数调用：RunState::hasRelic() 过滤已拥有遗物。
        if (!run_.hasRelic(id)) {
            pool.push_back(id);
        }
    }
    if (pool.empty()) {
        out_ << "\n[" << source << "] 没有可获得的遗物。\n";
        return;
    }

    // 函数调用：std::shuffle 用 ActRunner 的 Rng 打乱，保证同种子可复现。
    std::shuffle(pool.begin(), pool.end(), rng_.engine());
    if (pool.size() > 2) {
        pool.resize(2);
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

    // 函数调用：claimRelic() -> RunState::addRelic() 写入跨战斗遗物列表。
    const std::string& id = pool[static_cast<std::size_t>(pick - 1)];
    if (claimRelic(id)) {
        out_ << "获得遗物：" << relicName(id) << "\n";
    }
}

// 遗物领取的薄封装，方便以后在这里加日志/成就。
bool ActRunner::claimRelic(const std::string& id) {
    return run_.addRelic(id);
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
    const auto& state = engine_->state();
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

// 自动/控制台目标选择：优先集火血量最低的存活敌人，减少每回合受击次数。
// GUI 中由玩家点击 EnemyWidget 选择目标，不走这个函数。
std::string ActRunner::firstAliveEnemyId() const {
    const auto alive = engine_->state().aliveEnemies();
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
