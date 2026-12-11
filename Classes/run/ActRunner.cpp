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

ActRunner::ActRunner(std::istream& in, std::ostream& out, bool autoPlay, std::uint32_t seed,
                     CharacterId character)
    : in_(in), out_(out), autoPlay_(autoPlay), rng_(seed) {
    map_ = RunMap::generate();
    run_.startNewRun(character);
}

ActRunner::~ActRunner() = default;

bool ActRunner::run() {
    const CharacterDef& character = characterDef(run_.character());

    out_ << "========================================\n";
    out_ << " slay-the-sbire · 第一层：灰烬回廊\n";
    out_ << " 角色：" << character.name << "（" << character.mechanicName << "）\n";
    out_ << " 机制：" << character.mechanicText << "\n";
    out_ << " 目标：沿单条直线路线击败首领「余烬骑士」\n";
    out_ << "========================================\n\n";

    while (!map_.bossVisited() && run_.hp() > 0) {
        const auto options = map_.available();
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

        const int nodeId = options[static_cast<std::size_t>(index)];
        const MapNode& node = map_.node(nodeId);
        map_.enter(nodeId);

        out_ << "\n>>> 进入 " << RunMap::nodeTypeName(node.type) << " 节点\n";

        if (node.type == NodeType::Rest) {
            const int healed = std::max(1, run_.maxHp() * 3 / 10);
            run_.heal(healed);
            out_ << "营火：恢复 " << healed << " 点生命，当前 " << run_.hp() << "/" << run_.maxHp()
                 << "\n";
            continue;
        }

        if (node.type == NodeType::Treasure) {
            offerRelicReward("宝箱");
            continue;
        }

        const Encounter encounter = rollEncounter(node.type, rng_);
        out_ << "遭遇：" << encounter.name << "\n";
        if (!runBattle(encounter)) {
            out_ << "\n[失败] " << encounter.name << " 击败了你。\n";
            out_ << "本次挑战结束。\n";
            return false;
        }

        run_.setHp(engine_->state().player().hp());
        run_.recordBattleWon();
        out_ << "\n[胜利] 当前生命：" << run_.hp() << "/" << run_.maxHp() << "\n";

        if (node.type == NodeType::Boss) {
            out_ << "\n========================================\n";
            out_ << " 通关！你击败了余烬骑士。\n";
            out_ << " 角色：" << character.name << "   战斗胜利 " << run_.battlesWon()
                 << " 场   新增卡牌 " << run_.cardsAdded() << " 张\n";
            out_ << " 遗物：" << run_.relics().size() << " 件\n";
            for (const auto& id : run_.relics()) {
                out_ << "   - " << relicName(id) << "\n";
            }
            out_ << " 最终牌组（" << run_.deck().size() << " 张）：\n";
            for (const auto& id : run_.deck()) {
                if (auto card = CardLibrary::create(id)) {
                    out_ << "   - " << card->name() << "（" << card->cost() << " 费）\n";
                }
            }
            out_ << "========================================\n";
            return true;
        }

        offerCardReward();
        if (node.type == NodeType::Elite) {
            offerRelicReward("精英");
        }
    }

    out_ << "\n[失败] 本层挑战结束。\n";
    return false;
}

bool ActRunner::runBattle(const Encounter& encounter) {
    engine_ = std::make_unique<BattleEngine>();
    engine_->start(makeBattleSetup(run_, encounter, rng_.nextInt(1, 1000000)));

    int lastPrintedTurn = -1;
    int playsThisTurn = 0;
    int guard = 0;

    while (engine_->state().phase() == BattlePhase::PlayerTurn && guard++ < 500) {
        const auto& state = engine_->state();
        if (state.turn() != lastPrintedTurn) {
            lastPrintedTurn = state.turn();
            playsThisTurn = 0;
            if (autoPlay_) {
                printBattle(encounter);
            }
        }

        if (autoPlay_) {
            if (playsThisTurn >= 25) {
                engine_->endTurn();
                continue;
            }
            const int index = chooseAutoCard();
            if (index < 0) {
                engine_->endTurn();
                continue;
            }
            const auto result = engine_->playCard(index, firstAliveEnemyId());
            if (!result.ok) {
                engine_->endTurn();
            } else {
                engine_->flushPlayQueue();
                ++playsThisTurn;
            }
            continue;
        }

        printBattle(encounter);
        const int handSize = state.deck().handSize();
        out_ << "选择：1-" << handSize << " 出牌，0 结束回合 > ";
        const int choice = readChoice(0, handSize);
        if (choice == 0) {
            engine_->endTurn();
        } else {
            const auto result = engine_->playCard(choice - 1, firstAliveEnemyId());
            if (!result.ok) {
                out_ << "无法出牌：" << result.reason << "\n";
            } else {
                engine_->flushPlayQueue();
            }
        }
    }

    if (engine_->state().phase() == BattlePhase::Victory) {
        out_ << "战斗胜利！\n";
        return true;
    }
    return false;
}

void ActRunner::printMap() const {
    out_ << "\n----------------------------------------\n";
    out_ << "地图：\n";
    for (int row = 0; row < 5; ++row) {
        out_ << "  行" << (row + 1) << "：";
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

std::string ActRunner::describeNode(int id) const {
    const MapNode& node = map_.node(id);
    return "[" + std::to_string(id) + "]" + RunMap::nodeTypeName(node.type);
}

void ActRunner::printBattle(const Encounter& encounter) const {
    const auto& state = engine_->state();
    out_ << "\n----------------------------------------\n";
    out_ << encounter.name << "\n";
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

void ActRunner::offerCardReward() {
    const auto choices = CardLibrary::rewardChoices(rng_, run_.character(), 3);
    out_ << "\n[战斗奖励] 选择一张卡加入牌组：\n";
    for (int i = 0; i < static_cast<int>(choices.size()); ++i) {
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
        const std::string& id = choices[static_cast<std::size_t>(pick - 1)];
        if (run_.addCard(id)) {
            const auto card = CardLibrary::create(id);
            out_ << "已加入：" << (card ? card->name() : id) << "\n";
        }
    } else {
        out_ << "已跳过奖励。\n";
    }
}

void ActRunner::offerRelicReward(const std::string& source) {
    std::vector<std::string> pool;
    for (const auto& id : allRelicIds()) {
        if (!run_.hasRelic(id)) {
            pool.push_back(id);
        }
    }
    if (pool.empty()) {
        out_ << "\n[" << source << "] 没有可获得的遗物。\n";
        return;
    }

    std::shuffle(pool.begin(), pool.end(), rng_.engine());
    if (pool.size() > 2) {
        pool.resize(2);
    }

    out_ << "\n[" << source << " 遗物] 选择一件遗物：\n";
    for (int i = 0; i < static_cast<int>(pool.size()); ++i) {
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

    const std::string& id = pool[static_cast<std::size_t>(pick - 1)];
    if (claimRelic(id)) {
        out_ << "获得遗物：" << relicName(id) << "\n";
    }
}

bool ActRunner::claimRelic(const std::string& id) {
    return run_.addRelic(id);
}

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

std::string ActRunner::firstAliveEnemyId() const {
    const auto alive = engine_->state().aliveEnemies();
    if (alive.empty()) {
        return {};
    }

    // 自动/控制台模式优先集火血量最低的敌人，减少每回合承受的攻击次数。
    const Enemy* best = alive.front();
    for (const Enemy* enemy : alive) {
        if (enemy->hp() < best->hp()) {
            best = enemy;
        }
    }
    return best->id();
}

}  // namespace sbire
