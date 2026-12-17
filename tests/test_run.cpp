// =============================================================================
// 文件：tests/test_run.cpp
// 职责：关卡流程与内容库测试。
// 说明：覆盖内容库、地图、开战与结算、房间阶段、奖励校验和会话隔离。
// 调用关系：链接 core + data + run；不依赖 Cocos2d-x。
// =============================================================================

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "core/BattleEngine.h"
#include "core/Card.h"
#include "core/Rng.h"
#include "data/CardLibrary.h"
#include "data/CharacterLibrary.h"
#include "data/EnemyLibrary.h"
#include "data/RelicLibrary.h"
#include "run/ActRunner.h"
#include "run/BattleBuilder.h"
#include "run/Encounter.h"
#include "run/GameSession.h"
#include "run/RunMap.h"
#include "run/RunState.h"

namespace {

int g_failures = 0;

void expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        ++g_failures;
    }
}

void testCharacters() {
    const auto& characters = sbire::allCharacters();
    expect(characters.size() == 2, "there should be 2 playable characters");

    const auto& keeper = sbire::characterDef(sbire::CharacterId::LanternKeeper);
    expect(keeper.name == "守灯人", "keeper name");
    expect(keeper.resourceKey == "lantern_keeper", "keeper resourceKey");
    expect(sbire::characterResourceKey(sbire::CharacterId::LanternKeeper) == "lantern_keeper",
           "characterResourceKey helper");
    expect(keeper.maxHp == 70, "keeper keeps 70 max hp");
    expect(keeper.startingDeck.size() == 10, "keeper starts with 10 cards");
    expect(keeper.startingRelic == "ember_lamp", "keeper starts with 余烬灯");

    const auto& dancer = sbire::characterDef(sbire::CharacterId::AshDancer);
    expect(dancer.name == "灰烬舞者", "dancer name");
    expect(dancer.resourceKey == "ash_dancer", "dancer resourceKey");
    expect(dancer.maxHp == 62, "dancer starts with 62 max hp");
    expect(dancer.startingDeck.size() == 10, "dancer starts with 10 cards");
    expect(dancer.startingRelic == "cinder_bell", "dancer starts with 余烬铃");
    expect(dancer.mechanicName == "连击", "dancer combo mechanic");
}

void testCardLibrary() {
    auto strike = sbire::CardLibrary::create("strike");
    expect(strike != nullptr, "strike should exist");
    if (strike) {
        expect(strike->name() == "斩击", "strike name should be 斩击");
        expect(strike->cost() == 1, "strike should cost 1");
    }

    expect(sbire::CardLibrary::create("not_a_card") == nullptr,
           "unknown card should return nullptr");

    sbire::Rng rng(42);
    const auto choices =
        sbire::CardLibrary::rewardChoices(rng, sbire::CharacterId::LanternKeeper, 3);
    expect(choices.size() == 3, "reward should offer 3 cards");
    expect(std::set<std::string>(choices.begin(), choices.end()).size() == 3,
           "reward cards should be unique");

    const auto pool = sbire::CardLibrary::rewardPool(sbire::CharacterId::LanternKeeper);
    for (const auto& id : choices) {
        expect(std::set<std::string>(pool.begin(), pool.end()).count(id) == 1,
               "reward should come from the character pool");
    }

    const auto dancerPool = sbire::CardLibrary::rewardPool(sbire::CharacterId::AshDancer);
    const std::set<std::string> keeperSet(pool.begin(), pool.end());
    for (const auto& id : dancerPool) {
        expect(keeperSet.count(id) == 0,
               "keeper and dancer reward pools should not overlap");
        expect(sbire::CardLibrary::create(id) != nullptr,
               "every dancer reward card should be creatable");
    }
    for (const auto& id : pool) {
        expect(sbire::CardLibrary::create(id) != nullptr,
               "every keeper reward card should be creatable");
    }
}

void testRunState() {
    sbire::RunState run;
    expect(run.character() == sbire::CharacterId::LanternKeeper, "default character");
    expect(run.maxHp() == 70, "keeper starts with 70 max hp");
    expect(run.hp() == 70, "keeper starts at full hp");
    expect(run.deck().size() == 10, "starting deck should have 10 cards");
    expect(run.relics().size() == 1, "keeper starts with one relic");
    expect(run.hasRelic("ember_lamp"), "keeper starts with 余烬灯");

    sbire::RunState dancer;
    dancer.startNewRun(sbire::CharacterId::AshDancer);
    expect(dancer.maxHp() == 62 && dancer.deck().size() == 10,
           "dancer run starts with 62 hp and 10 cards");
    expect(dancer.hasRelic("cinder_bell"), "dancer starts with 余烬铃");

    expect(run.addCard("heavy_strike"), "known card should be added");
    expect(run.deck().size() == 11, "deck should grow to 11");
    expect(!run.addCard("not_a_card"), "unknown card should be rejected");
    expect(run.deck().size() == 11, "rejected card should not change deck");
    expect(run.cardsAdded() == 1, "only the accepted card counts");

    expect(run.addRelic("ash_charm"), "ash charm should be added");
    expect(run.maxHp() == 78, "ash charm raises max hp by 8");
    expect(run.hp() == 78, "ash charm also heals the added max hp");
    expect(!run.addRelic("ash_charm"), "duplicate relic should be rejected");
    expect(!run.addRelic("not_a_relic"), "unknown relic should be rejected");

    expect(run.addCard("heavy_strike"), "another copy of a known card should be accepted");
    expect(std::count(run.deck().begin(), run.deck().end(), "heavy_strike") == 2 &&
               run.cardsAdded() == 2,
           "duplicate cards count as separate additions");

    run.setHp(-1);
    expect(run.hp() == 0, "negative hp should clamp to zero");
    run.setHp(20);
    run.heal(-5);
    expect(run.hp() == 20, "non-positive healing should have no effect");
    run.heal(100);
    expect(run.hp() == 78, "heal should clamp to max");
    run.setHp(200);
    expect(run.hp() == 78, "hp should clamp to max");
}

void testRunMap() {
    sbire::RunMap map = sbire::RunMap::generate(42);

    std::string reason;
    expect(map.validate(&reason), "generated map should validate: " + reason);
    expect(map.rows() == 15, "StS-style map should have 15 floors");
    expect(map.columns() == 7, "StS-style map should have 7 columns");
    expect(map.nodes().size() >= 20, "generated map should have enough nodes");

    int startCount = 0;
    int bossCount = 0;
    for (const auto& node : map.nodes()) {
        if (node.type == sbire::NodeType::Start) {
            ++startCount;
        }
        if (node.type == sbire::NodeType::Boss) {
            ++bossCount;
        }
    }
    expect(startCount == 1, "map should have exactly one start");
    expect(bossCount == 1, "map should have exactly one boss");

    const int startId = map.startNodeId();
    expect(startId >= 0, "start node should exist");
    auto first = map.available();
    expect(first.size() == 1 && first.front() == startId, "only the start node is initially available");

    map.enter(startId);
    auto branches = map.available();
    expect(branches.size() >= 2, "start should branch into at least two paths");
    expect(branches.size() <= 3, "start should have at most three branches");

    int guard = 0;
    while (!map.bossVisited() && guard++ < 100) {
        const auto options = map.available();
        expect(!options.empty(), "every visited node should have a path to the boss");
        if (options.empty()) {
            break;
        }
        map.enter(options.front());
    }
    expect(map.bossVisited(), "walking available nodes should reach the boss");
    expect(map.available().empty(), "no nodes after boss");

    sbire::RunMap again = sbire::RunMap::generate(42);
    expect(again.nodes().size() == map.nodes().size(), "same seed should generate the same node count");
    bool same = again.nodes().size() == map.nodes().size();
    for (std::size_t i = 0; same && i < again.nodes().size(); ++i) {
        const auto& a = again.nodes()[i];
        const auto& b = map.nodes()[i];
        same = a.row == b.row && a.column == b.column && a.type == b.type &&
               a.next == b.next;
    }
    expect(same, "same seed should generate the same topology and types");

    // 多随机种子回归：生成器必须稳定，不能偶尔产出坏图。
    for (std::uint32_t seed = 1; seed <= 100; ++seed) {
        sbire::RunMap candidate = sbire::RunMap::generate(seed);
        std::string candidateReason;
        expect(candidate.validate(&candidateReason),
               "seed " + std::to_string(seed) + " should validate: " + candidateReason);
        expect(candidate.nodes().size() >= 20,
               "seed " + std::to_string(seed) + " should have enough nodes");

        int maxRowNodes = 0;
        for (int row = 0; row <= candidate.bossRow(); ++row) {
            int rowNodes = 0;
            for (const auto& node : candidate.nodes()) {
                if (node.row == row) {
                    ++rowNodes;
                }
            }
            maxRowNodes = std::max(maxRowNodes, rowNodes);
        }
        expect(maxRowNodes >= 3,
               "seed " + std::to_string(seed) + " should not fall back to two lanes");
    }
}

void testEncounters() {
    sbire::Rng rng(7);

    const auto early = sbire::rollEncounter(sbire::NodeType::Battle, 1, rng);
    expect(!early.elite && !early.boss, "normal battle is not elite/boss");
    expect(early.difficulty == sbire::DifficultyTag::Easy ||
               early.difficulty == sbire::DifficultyTag::Normal,
           "early normal battle stays in easy/normal band");
    expect(early.enemies.size() >= 1 && early.enemies.size() <= 2,
           "normal battle has one or two enemies");
    expect((early.name.find(" + ") != std::string::npos) == (early.enemies.size() == 2),
           "normal battle name matches enemy count");
    for (const auto& enemy : early.enemies) {
        expect(enemy.hpBonus == -8 || enemy.hpBonus == -2,
               "early normal battle uses easy/normal hp adjustment");
        expect(enemy.strengthBonus == 0, "early normal battle has no strength bonus");
        expect(sbire::isKnownEnemy(enemy.id), "normal battle uses a known enemy");
    }

    const auto late = sbire::rollEncounter(sbire::NodeType::Battle, 15, rng);
    expect(late.difficulty == sbire::DifficultyTag::Hard,
           "late normal battle is forced into hard band");
    for (const auto& enemy : late.enemies) {
        expect(enemy.hpBonus == 4, "late normal battle uses hard hp adjustment");
        expect(enemy.strengthBonus == 0, "late normal battle has no strength bonus");
    }

    // 每个层数都采样，确认不会跨出允许的难度带。
    for (int row = 1; row <= 15; ++row) {
        for (int sample = 0; sample < 20; ++sample) {
            sbire::Rng sampleRng(static_cast<std::uint32_t>(row * 100 + sample));
            const auto encounter =
                sbire::rollEncounter(sbire::NodeType::Battle, row, sampleRng);
            const bool allowed =
                row <= 4
                    ? (encounter.difficulty == sbire::DifficultyTag::Easy ||
                       encounter.difficulty == sbire::DifficultyTag::Normal)
                    : row <= 9
                          ? (encounter.difficulty == sbire::DifficultyTag::Normal ||
                             encounter.difficulty == sbire::DifficultyTag::Hard)
                          : encounter.difficulty == sbire::DifficultyTag::Hard;
            expect(allowed, "row " + std::to_string(row) + " stays in its difficulty band");
            expect(!encounter.enemies.empty(), "normal encounter always has enemies");
        }
    }

    const auto elite = sbire::rollEncounter(sbire::NodeType::Elite, 8, rng);
    expect(elite.elite, "elite encounter is marked elite");
    expect(elite.difficulty == sbire::DifficultyTag::Elite,
           "elite encounter uses elite difficulty tag");
    expect(elite.enemies.size() == 1, "elite encounter has one elite enemy");
    for (const auto& enemy : elite.enemies) {
        expect(enemy.hpBonus == 10, "elite applies elite hp adjustment");
        expect(enemy.strengthBonus == 1, "elite applies one strength");
        expect(sbire::isKnownEnemy(enemy.id), "elite uses a known enemy");
    }

    const auto boss = sbire::rollEncounter(sbire::NodeType::Boss, 16, rng);
    expect(boss.boss, "boss encounter is marked boss");
    expect(boss.difficulty == sbire::DifficultyTag::Boss,
           "boss encounter uses boss difficulty tag");
    expect(boss.enemies.size() == 1, "boss encounter has one boss");
    expect(boss.enemies[0].id == "ember_knight" || boss.enemies[0].id == "lamp_eater",
           "boss pool contains ember knight or lamp eater");
    expect(boss.enemies[0].hpBonus == 16, "boss applies boss hp adjustment");
    expect(boss.enemies[0].strengthBonus == 1, "boss applies one strength");
}

void testBattleSetup() {
    sbire::RunState run;
    run.setHp(40);

    sbire::Encounter encounter;
    encounter.name = "灰烬狼 + 腐化藤蔓";
    encounter.enemies.push_back({"ash_wolf", 0, 0});
    encounter.enemies.push_back({"corrupt_vine", 0, 0});

    sbire::BattleSetup setup = sbire::makeBattleSetup(run, encounter, 99);
    expect(setup.character == run.character(), "setup keeps character");
    expect(setup.playerMaxHp == run.maxHp(), "setup keeps max hp");
    expect(setup.playerHp == 40, "setup keeps current hp");
    expect(setup.deck.size() == run.deck().size(), "setup copies the deck");
    expect(setup.enemies.size() == 2, "setup creates both enemies");
    expect(setup.enemies[0] && setup.enemies[0]->name() == "灰烬狼", "setup first enemy name");
    expect(setup.enemies[1] && setup.enemies[1]->name() == "腐化藤蔓",
           "setup second enemy name");
    expect(setup.enemies[0]->id() != setup.enemies[1]->id(), "enemy ids must be unique");
    expect(setup.relics.size() == run.relics().size(), "setup copies relics");
}

// 治疗量的边界在独立进度上测试，真实营火是否只用一次另由会话测试覆盖。
void testRestHealing() {
    sbire::RunState run;
    for (const int hp : {40, 68, 70}) {
        run.setHp(hp);
        const int preview = run.restHealAmount();
        expect(preview == std::min(21, 70 - hp), "rest preview uses missing hp");
        run.heal(preview);
        expect(run.hp() - hp == preview, "rest preview equals actual healing");
    }
    run.addRelic("ash_charm");
    run.setHp(40);
    expect(run.restHealAmount() == 23, "rest uses the increased maximum and rounds down");
}

void testSettlementLifecycle() {
    sbire::RunState run;
    sbire::BattleState result(run.character(), "守灯人", 70, 48, {}, {}, {}, 42);
    result.setPhase(sbire::BattlePhase::PlayerTurn);
    expect(!run.settleBattle(3, result) && run.hp() == 70, "ignore an unfinished fight");
    result.setPhase(sbire::BattlePhase::Victory);
    expect(!run.settleBattle(-1, result), "a missing node cannot be settled");
    expect(run.settleBattle(3, result), "the first win counts");
    result.player().takeDamage(11);
    expect(run.settleBattle(6, result) && run.battlesWon() == 2, "another node counts");
    expect(!run.settleBattle(3, result) && run.battlesWon() == 2, "an earlier node stays settled");

    run.startNewRun(sbire::CharacterId::LanternKeeper);
    result.setPhase(sbire::BattlePhase::Defeat);
    result.player().takeDamage(result.player().hp());
    expect(run.settleBattle(3, result), "new runs can reuse node ids");
    expect(run.hp() == 0 && run.battlesWon() == 0, "defeat writes hp without a win");
    expect(!run.settleBattle(3, result), "defeat is only settled once");
}

// 用一只 6 点生命的灰烬狼固定胜负。空过一回合再打斩击，确保战斗和整局生命不同。
void testRunStateAcrossBattles() {
    sbire::RunState run;
    const auto initialDeck = run.deck();
    const auto initialRelics = run.relics();
    // 直接验证 RunState 的跨战斗继承，固定奖励与实际会话的随机候选分开测试。
    run.setHp(50);
    sbire::Encounter first;
    first.enemies.push_back({"ash_wolf", -38, 0});
    auto setup = sbire::makeBattleSetup(run, first, 42);
    setup.deck = {sbire::CardLibrary::create("strike")};
    sbire::BattleEngine battle;
    battle.start(std::move(setup));
    expect(battle.endTurn().ok, "let the wolf attack");
    expect(!run.settleBattle(3, battle.state()) && run.hp() == 50, "no writeback during player turn");
    expect(battle.playCard(0, "enemy_0").ok, "play the finishing strike");
    battle.resolveNextCard();
    expect(run.settleBattle(3, battle.state()) && run.hp() == 48, "write back remaining hp on victory");
    expect(run.addCard("heavy_strike"), "claim the card reward");
    expect(run.addRelic("ash_charm"), "claim the relic reward");
    expect(!run.addRelic("ash_charm"), "a duplicate charm should have no effect");
    expect(!run.settleBattle(3, battle.state()), "reject a second settlement after rewards");
    expect(run.hp() == 56 && run.maxHp() == 78, "a stale battle cannot overwrite the charm");
    expect(run.cardsAdded() == 1 && run.battlesWon() == 1, "count this battle only once");
    expect(run.relics() == std::vector<std::string>{"ember_lamp", "ash_charm"},
           "relic order should follow acquisition order");

    sbire::Encounter encounter;
    encounter.enemies.push_back({"ash_wolf", 0, 0});
    sbire::BattleEngine engine;
    engine.start(sbire::makeBattleSetup(run, encounter, 42));
    expect(engine.started(), "the next battle should start");
    if (!engine.started()) {
        return;
    }
    const auto& state = engine.state();
    expect(state.player().hp() == 56 && state.player().maxHp() == 78,
           "the new battle inherits hp without applying the charm again");
    expect(state.deck().totalSize() == static_cast<int>(initialDeck.size()) + 1,
           "the next battle includes the reward card");
    // 空过一轮，灰烬狼攻击 7，余烬灯给的 5 点护盾先抵扣。
    expect(engine.endTurn().ok, "the wolf should get a turn");
    expect(state.player().hp() == 54 && run.hp() == 56,
           "damage changes only the combat actor until the caller writes hp back");

    run.startNewRun(sbire::CharacterId::LanternKeeper);
    expect(run.hp() == 70 && run.maxHp() == 70, "restart clears the charm bonus");
    expect(run.deck() == initialDeck && run.relics() == initialRelics,
           "restart restores the original cards and relics");
    expect(run.cardsAdded() == 0 && run.battlesWon() == 0, "restart clears both counters");
}

// 以下测试只通过会话提交移动、休息和领奖，不给会话提供可写的玩家进度。
using sbire::CharacterId;
using sbire::GameSession;
using sbire::NodeType;
using sbire::RelicOffer;
using sbire::RunPhase;

// 使用真实地图选路。只替换本场战斗的牌与敌人，使测试不依赖自动策略能否打赢。
bool winBattle(GameSession& session) {
    if (session.phase() != RunPhase::Battle || !session.hasBattle()) {
        return false;
    }
    sbire::Encounter fight;
    fight.enemies.push_back({"ash_wolf", -38, 0});
    auto setup = sbire::makeBattleSetup(session.run(), fight, 42);
    setup.deck = {sbire::CardLibrary::create("strike")};
    auto& engine = session.battle();
    engine.start(std::move(setup));
    // 先受一次伤，保证接下来能检测到实际的生命写回和营火恢复。
    if (!engine.endTurn().ok || !engine.playCard(0, "enemy_0").ok) {
        return false;
    }
    engine.flushPlayQueue();
    return session.settleBattle() && engine.state().phase() == sbire::BattlePhase::Victory;
}

// 从目标反向沿父边选一条路。只完成途经的房间，抵达目标后保留待操作阶段。
bool reach(GameSession& session, NodeType type) {
    const auto& map = session.map();
    const auto it = std::find_if(map.nodes().begin(), map.nodes().end(),
                                 [type](const auto& node) { return node.type == type; });
    if (it == map.nodes().end()) {
        return false;
    }
    std::vector<int> route{it->id};
    while (route.back() != map.startNodeId()) {
        const auto& parents = map.node(route.back()).parents;
        if (parents.empty() || route.size() >= map.nodes().size()) {
            return false;
        }
        route.push_back(parents.front());
    }
    for (auto step = route.rbegin(); step != route.rend(); ++step) {
        if (!session.enterNode(*step)) {
            return false;
        }
        if (*step == it->id) {
            return true;
        }
        // 中途不加新牌，精英有遗物时照常领取，其他房间直接离开。
        if (session.phase() == RunPhase::Battle &&
            (!winBattle(session) || !session.skipCardReward())) {
            return false;
        }
        if (session.phase() == RunPhase::RelicReward) {
            if (session.relicRewards().empty() ||
                !session.claimRelic(session.relicRewards().front())) {
                return false;
            }
        }
        if (session.phase() != RunPhase::Map && !session.leaveRoom()) {
            return false;
        }
    }
    return false;
}

// 路线可达并不代表现在能走。校验失败也不应重抽候选或清空战斗。
void testSessionGuards() {
    GameSession s(CharacterId::LanternKeeper, 42);
    expect(!s.rest() && !s.leaveRoom() && !s.claimCard("strike") &&
               !s.claimRelic("ash_charm") && !s.skipCardReward() && !s.settleBattle(),
           "map rejects all room-only commands");
    expect(!s.enterNode(s.map().bossNodeId()), "cannot skip the route");
    if (!reach(s, NodeType::Battle) || s.map().available().empty()) {
        expect(false, "reach first battle");
        return;
    }
    const int current = s.map().currentNode();
    const int next = s.map().available().front();
    auto* engine = &s.battle();
    expect(!s.enterNode(next) && s.map().currentNode() == current && &s.battle() == engine,
           "unfinished battle keeps its engine and node");
    expect(!s.settleBattle() && !s.rest() && !s.claimCard("strike"), "battle still active");
    if (!winBattle(s)) {
        expect(false, "finish normal battle");
        return;
    }
    const auto choices = s.cardRewards();
    expect(s.phase() == RunPhase::Reward && !s.bossDefeated() && choices.size() == 3 &&
               s.run().hp() == s.battle().state().player().hp() && s.run().battlesWon() == 1,
           "win writes back hp once before rewards");
    // strike 是已知的初始牌，当前不在奖励池内，单凭工厂能造出它不能通过校验。
    expect(!s.enterNode(next) && !s.settleBattle() && !s.claimCard("strike") &&
               !s.claimRelic("ash_charm") && !s.leaveRoom() && s.cardRewards() == choices,
           "invalid commands leave reward choices unchanged");
    if (!choices.empty()) {
        expect(s.claimCard(choices.front()) && !s.claimCard(choices.front()) &&
                   !s.skipCardReward() && s.cardRewards().empty() && s.run().cardsAdded() == 1,
               "consume exactly one card choice");
    }
    // 第二场使用真实组装结果，核对刚领取的牌和生命都能跨场继承。
    expect(s.enterNode(next) && s.hasBattle() && s.battle().state().deck().totalSize() == 11 &&
               s.battle().state().player().hp() == s.run().hp(), "real next battle uses rewards");
    expect(winBattle(s), "second battle can settle");
    s.startNewRun(CharacterId::LanternKeeper, 42);
    expect(s.phase() == RunPhase::Map && !s.hasBattle() && s.cardRewards().empty() &&
               !s.skipCardReward() && s.run().battlesWon() == 0 && s.run().cardsAdded() == 0,
           "restart drops unclaimed rewards and clears old progress");
}

// 两种入口的候选数不同，但都必须先处理卡牌，再领取至多一件遗物。
void testSessionRooms() {
    for (const auto offer : {RelicOffer::Single, RelicOffer::ChooseFromTwo}) {
        GameSession s(CharacterId::LanternKeeper, 42, offer);
        const std::size_t count = offer == RelicOffer::Single ? 1 : 2;
        if (!reach(s, NodeType::Elite) || !winBattle(s) || s.relicRewards().empty()) {
            expect(false, "reach elite rewards");
            continue;
        }
        const auto relics = s.relicRewards();
        expect(relics.size() == count && !s.claimRelic(relics.front()), "card decision first");
        // 同时覆盖选牌和跳过两条路径，精英遗物都应保持不变。
        const bool decided = offer == RelicOffer::Single
                                 ? s.skipCardReward()
                                 : !s.cardRewards().empty() && s.claimCard(s.cardRewards().front());
        expect(decided && s.phase() == RunPhase::RelicReward && s.relicRewards() == relics &&
                   !s.skipCardReward() && !s.leaveRoom() && !s.claimRelic("ember_lamp"),
               "elite still owes one relic after card decision");
        // 还没拥有的合法遗物也必须在本次候选内，防止只靠 RunState 的去重通过测试。
        const auto all = sbire::allRelicIds();
        const auto outside = std::find_if(all.begin(), all.end(), [&](const auto& id) {
            return !s.run().hasRelic(id) && std::find(relics.begin(), relics.end(), id) == relics.end();
        });
        expect(outside != all.end() && !s.claimRelic(*outside) && !s.run().hasRelic(*outside) &&
                   s.relicRewards() == relics, "reject unowned relic outside this offer");
        expect(s.claimRelic(relics.back()) && s.run().hasRelic(relics.back()) &&
                   !s.claimRelic(relics.front()) && s.phase() == RunPhase::Map &&
                   s.relicRewards().empty() && !s.settleBattle(), "consume one elite relic");

        s.startNewRun(CharacterId::LanternKeeper, 42);
        if (!reach(s, NodeType::Treasure) || s.relicRewards().empty()) {
            expect(false, "reach treasure");
            continue;
        }
        const auto item = s.relicRewards().front();
        expect(!s.rest() && !s.claimCard("strike"), "treasure rejects other room commands");
        if (offer == RelicOffer::Single) {
            expect(s.leaveRoom() && !s.claimRelic(item) && !s.run().hasRelic(item),
                   "leave without picking up");
        } else {
            expect(s.claimRelic(item) && !s.claimRelic(item) && !s.leaveRoom(),
                   "treasure cannot be picked twice");
        }
        expect(s.phase() == RunPhase::Map && s.relicRewards().empty(), "treasure closed");
    }

    GameSession camp(CharacterId::LanternKeeper, 42);
    if (!reach(camp, NodeType::Rest)) {
        expect(false, "reach camp");
        return;
    }
    const int hp = camp.run().hp();
    const int preview = camp.restHealAmount();
    expect(preview > 0 && camp.rest() && camp.run().hp() == hp + preview &&
               !camp.rest() && !camp.leaveRoom() && camp.restHealAmount() == 0,
           "camp preview and one-time heal agree");
    camp.startNewRun(CharacterId::LanternKeeper, 42);
    expect(reach(camp, NodeType::Rest) && camp.leaveRoom() && !camp.rest() &&
               camp.run().hp() == hp, "leave camp without healing");
}

// 真实战败和首领胜利都要停在终局。仅进入首领节点不能提前通关。
void testSessionEndings() {
    GameSession s(CharacterId::LanternKeeper, 42);
    if (!reach(s, NodeType::Battle) || s.map().available().empty()) {
        expect(false, "start defeat case");
        return;
    }
    for (int i = 0; i < 50 && !s.battle().finished(); ++i) {
        s.battle().endTurn();
    }
    expect(s.settleBattle() && s.phase() == RunPhase::Defeat && !s.settleBattle() &&
               !s.rest() && !s.claimRelic("ash_charm") && s.run().hp() == 0 &&
               !s.enterNode(s.map().available().front()), "death cannot be undone by room commands");
    s.startNewRun(CharacterId::LanternKeeper, 42);
    expect(reach(s, NodeType::Boss) && s.map().bossVisited() && !s.bossDefeated() &&
               winBattle(s) && s.phase() == RunPhase::Victory && s.bossDefeated() &&
               !s.settleBattle() && !s.skipCardReward() && s.cardRewards().empty() &&
               s.relicRewards().empty(), "boss win ends run without rewards");
}

// 单独测试正式开战入口，空列表、全错和部分缺失的模板都不能创建残缺战斗。
void testInvalidEncounters() {
    sbire::RunState run;
    sbire::Rng rng(7);
    auto invalid = sbire::rollEncounter(NodeType::Rest, 0, rng);
    expect(invalid.enemies.empty() && !sbire::createBattle(run, invalid, 7), "no enemies");
    invalid.enemies.push_back({"missing", 0, 0});
    expect(!sbire::createBattle(run, invalid, 7), "unknown enemy");
    invalid.enemies.push_back({"ash_wolf", 0, 0});
    expect(!sbire::createBattle(run, invalid, 7), "partial encounter");
}

// 控制台可独立运行，不能覆盖图形版正在进行的会话。输入结束也要正常退出。
void testConsoleIsolation() {
    auto& gui = GameSession::instance();
    gui.startNewRun(CharacterId::LanternKeeper, 42);
    expect(reach(gui, NodeType::Battle), "GUI session active");
    const int node = gui.map().currentNode();
    std::istringstream in;
    std::ostringstream out;
    sbire::ActRunner manual(in, out, false, 0);
    expect(!manual.run() && out.str().find("本局放弃") != std::string::npos, "EOF on route");
    std::ostringstream log;
    sbire::ActRunner automatic(in, log, true, 42);
    const bool cleared = automatic.run();
    expect(log.str().find("[错误]") == std::string::npos &&
               log.str().find(cleared ? "通关！" : "[失败]") != std::string::npos,
           "automatic run reaches a normal ending");
    expect(gui.phase() == RunPhase::Battle && gui.map().currentNode() == node &&
               gui.run().battlesWon() == 0, "CLI does not touch singleton");
}

}  // namespace

// 先验证各个模块，再通过会话和控制台验证整局流程。
int main() {
    testCharacters();
    testCardLibrary();
    testRunState();
    testRunMap();
    testEncounters();
    testBattleSetup();
    testRestHealing();
    testSettlementLifecycle();
    testRunStateAcrossBattles();
    testSessionGuards();
    testSessionRooms();
    testSessionEndings();
    testInvalidEncounters();
    testConsoleIsolation();

    if (g_failures == 0) {
        std::cout << "All run tests passed.\n";
        return 0;
    }
    std::cerr << g_failures << " test(s) failed.\n";
    return 1;
}
