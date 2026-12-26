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
#include "play/LocalGamePort.h"
#include "run/ActRunner.h"
#include "run/BattleBuilder.h"
#include "run/Encounter.h"
#include "run/GameSession.h"
#include "run/RunMap.h"
#include "run/RunState.h"

namespace sbire {
// 测试在同一个地图节点换入可控的短战斗。产品代码只公开只读战况。
struct GameSessionTestAccess {
    static void start(GameSession& game, BattleSetup setup) {
        game.activeBattle().start(std::move(setup));
    }
    static bool settle(GameSession& game) {
        return game.settleBattle();
    }
};
}  // namespace sbire

namespace {
using sbire::GameSessionTestAccess;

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
    expect(keeper.name == "捧腹奶蛙", "keeper name");
    expect(keeper.resourceKey == "lantern_keeper", "keeper resourceKey");
    expect(sbire::characterResourceKey(sbire::CharacterId::LanternKeeper) == "lantern_keeper",
           "characterResourceKey helper");
    expect(keeper.maxHp == 70, "keeper keeps 70 max hp");
    expect(keeper.startingDeck.size() == 10, "keeper starts with 10 cards");
    expect(keeper.startingRelic == "ember_lamp", "keeper starts with 笑死护肚贴");

    const auto& dancer = sbire::characterDef(sbire::CharacterId::AshDancer);
    expect(dancer.name == "不知火蛙", "dancer name");
    expect(dancer.resourceKey == "ash_dancer", "dancer resourceKey");
    expect(dancer.maxHp == 62, "dancer starts with 62 max hp");
    expect(dancer.startingDeck.size() == 10, "dancer starts with 10 cards");
    expect(dancer.startingRelic == "cinder_bell", "dancer starts with 安迪写真集");
    expect(dancer.mechanicName == "嘎嘎提拉赛", "dancer combo mechanic");
}

void testCardLibrary() {
    auto strike = sbire::CardLibrary::create("strike");
    expect(strike != nullptr, "strike should exist");
    if (strike) {
        expect(strike->name() == "打击", "strike name should be 打击");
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
        expect(keeperSet.count(id) == 0, "keeper and dancer reward pools should not overlap");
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
    expect(map.bossRow() == 16, "StS-style map should have 15 floors plus boss");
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
    expect(first.size() == 1 && first.front() == startId,
           "only the start node is initially available");

    map.enter(startId);
    auto branches = map.available();
    expect(branches.size() >= 2, "start should branch into at least two paths");
    expect(branches.size() <= 3, "start should have at most three branches");

    int guard = 0;
    const auto bossVisited = [&]() {
        const int bossId = map.bossNodeId();
        return bossId >= 0 && map.node(bossId).visited;
    };
    while (!bossVisited() && guard++ < 100) {
        const auto options = map.available();
        expect(!options.empty(), "every visited node should have a path to the boss");
        if (options.empty()) {
            break;
        }
        map.enter(options.front());
    }
    expect(bossVisited(), "walking available nodes should reach the boss");
    expect(map.available().empty(), "no nodes after boss");

    sbire::RunMap again = sbire::RunMap::generate(42);
    expect(again.nodes().size() == map.nodes().size(),
           "same seed should generate the same node count");
    bool same = again.nodes().size() == map.nodes().size();
    for (std::size_t i = 0; same && i < again.nodes().size(); ++i) {
        const auto& a = again.nodes()[i];
        const auto& b = map.nodes()[i];
        same = a.row == b.row && a.column == b.column && a.type == b.type && a.next == b.next;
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
            const auto encounter = sbire::rollEncounter(sbire::NodeType::Battle, row, sampleRng);
            const bool allowed = row <= 4 ? (encounter.difficulty == sbire::DifficultyTag::Easy ||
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
    encounter.name = "奶狗 + 豆奶";
    encounter.enemies.push_back({"ash_wolf", 0, 0});
    encounter.enemies.push_back({"corrupt_vine", 0, 0});

    sbire::BattleSetup setup = sbire::makeBattleSetup(run, encounter, 99);
    expect(setup.character == run.character(), "setup keeps character");
    expect(setup.playerMaxHp == run.maxHp(), "setup keeps max hp");
    expect(setup.playerHp == 40, "setup keeps current hp");
    expect(setup.deck.size() == run.deck().size(), "setup copies the deck");
    expect(setup.enemies.size() == 2, "setup creates both enemies");
    expect(setup.enemies[0] && setup.enemies[0]->name() == "奶狗", "setup first enemy name");
    expect(setup.enemies[1] && setup.enemies[1]->name() == "豆奶", "setup second enemy name");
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
    sbire::BattleState result(sbire::PlayerSetup{run.character(), "捧腹奶蛙", 70, 48, {}, {}, 42},
                              std::nullopt, {});
    result.setPhase(sbire::BattlePhase::PlayerTurn);
    expect(!run.settleBattle(3, result, 0) && run.hp() == 70, "ignore an unfinished fight");
    result.setPhase(sbire::BattlePhase::Victory);
    expect(!run.settleBattle(-1, result, 0), "a missing node cannot be settled");
    expect(run.settleBattle(3, result, 0), "the first win counts");
    result.player().takeDamage(11);
    expect(run.settleBattle(6, result, 0) && run.battlesWon() == 2, "another node counts");
    expect(!run.settleBattle(3, result, 0) && run.battlesWon() == 2,
           "an earlier node stays settled");

    run.startNewRun(sbire::CharacterId::LanternKeeper);
    result.setPhase(sbire::BattlePhase::Defeat);
    result.player().takeDamage(result.player().hp());
    expect(run.settleBattle(3, result, 0), "new runs can reuse node ids");
    expect(run.hp() == 0 && run.battlesWon() == 0, "defeat writes hp without a win");
    expect(!run.settleBattle(3, result, 0), "defeat is only settled once");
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
    expect(battle.setEnded(0, true).ok, "let the wolf attack");
    expect(!run.settleBattle(3, battle.state(), 0) && run.hp() == 50,
           "no writeback during player turn");
    expect(battle.playCard(0, 0, "enemy_0").ok, "play the finishing strike");
    expect(run.settleBattle(3, battle.state(), 0) && run.hp() == 48,
           "write back remaining hp on victory");
    expect(run.addCard("heavy_strike"), "claim the card reward");
    expect(run.addRelic("ash_charm"), "claim the relic reward");
    expect(!run.addRelic("ash_charm"), "a duplicate charm should have no effect");
    expect(!run.settleBattle(3, battle.state(), 0), "reject a second settlement after rewards");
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
    const int deckCount =
        state.deck().drawPileSize() + state.deck().handSize() + state.deck().discardPileSize();
    expect(deckCount == static_cast<int>(initialDeck.size()) + 1,
           "the next battle includes the reward card");
    // 空过一轮，灰烬狼攻击 7，余烬灯给的 5 点护盾先抵扣。
    expect(engine.setEnded(0, true).ok, "the wolf should get a turn");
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
    GameSessionTestAccess::start(session, std::move(setup));
    const auto& engine = session.battle();
    // 先受一次伤，再通过正式操作入口出牌及结算。
    if (!session.submit(0, sbire::EndTurn{}).ok)
        return false;
    const auto token = engine.state().deck().tokenAt(0, 0);
    if (!session.submit(0, sbire::PlayCard{token, "enemy_0"}).ok)
        return false;
    return engine.state().phase() == sbire::BattlePhase::Victory;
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
    expect(!s.rest() && !s.leaveRoom() && !s.claimCard("strike") && !s.claimRelic("ash_charm") &&
               !s.skipCardReward() && !GameSessionTestAccess::settle(s),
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
    expect(!GameSessionTestAccess::settle(s) && !s.rest() && !s.claimCard("strike"),
           "battle still active");
    if (!winBattle(s)) {
        expect(false, "finish normal battle");
        return;
    }
    const auto choices = s.cardRewards();
    expect(s.phase() == RunPhase::Reward && choices.size() == 3 &&
               s.run().hp() == s.battle().state().player().hp() && s.run().battlesWon() == 1,
           "win writes back hp once before rewards");
    // strike 是已知的初始牌，当前不在奖励池内，单凭工厂能造出它不能通过校验。
    expect(!s.enterNode(next) && !GameSessionTestAccess::settle(s) && !s.claimCard("strike") &&
               !s.claimRelic("ash_charm") && !s.leaveRoom() && s.cardRewards() == choices,
           "invalid commands leave reward choices unchanged");
    if (!choices.empty()) {
        expect(s.claimCard(choices.front()) && !s.claimCard(choices.front()) &&
                   !s.skipCardReward() && s.cardRewards().empty() && s.run().cardsAdded() == 1,
               "consume exactly one card choice");
    }
    // 第二场使用真实组装结果，核对刚领取的牌和生命都能跨场继承。
    expect(s.enterNode(next) && s.hasBattle() &&
               s.battle().state().deck().drawPileSize() + s.battle().state().deck().handSize() +
                       s.battle().state().deck().discardPileSize() ==
                   11 &&
               s.battle().state().player().hp() == s.run().hp(),
           "real next battle uses rewards");
    expect(winBattle(s), "second battle can settle");
    GameSession fresh(CharacterId::LanternKeeper, 42);
    expect(fresh.phase() == RunPhase::Map && !fresh.hasBattle() && fresh.cardRewards().empty() &&
               !fresh.skipCardReward() && fresh.run().battlesWon() == 0 &&
               fresh.run().cardsAdded() == 0,
           "fresh session starts clean without old rewards or progress");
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
            return !s.run().hasRelic(id) &&
                   std::find(relics.begin(), relics.end(), id) == relics.end();
        });
        expect(outside != all.end() && !s.claimRelic(*outside) && !s.run().hasRelic(*outside) &&
                   s.relicRewards() == relics,
               "reject unowned relic outside this offer");
        expect(s.claimRelic(relics.back()) && s.run().hasRelic(relics.back()) &&
                   !s.claimRelic(relics.front()) && s.phase() == RunPhase::Map &&
                   s.relicRewards().empty() && !GameSessionTestAccess::settle(s),
               "consume one elite relic");

        GameSession treasure(CharacterId::LanternKeeper, 42, offer);
        if (!reach(treasure, NodeType::Treasure) || treasure.relicRewards().empty()) {
            expect(false, "reach treasure");
            continue;
        }
        const auto item = treasure.relicRewards().front();
        expect(!treasure.rest() && !treasure.claimCard("strike"),
               "treasure rejects other room commands");
        if (offer == RelicOffer::Single) {
            expect(treasure.leaveRoom() && !treasure.claimRelic(item) &&
                       !treasure.run().hasRelic(item),
                   "leave without picking up");
        } else {
            expect(treasure.claimRelic(item) && !treasure.claimRelic(item) &&
                       !treasure.leaveRoom(),
                   "treasure cannot be picked twice");
        }
        expect(treasure.phase() == RunPhase::Map && treasure.relicRewards().empty(),
               "treasure closed");
    }

    GameSession camp(CharacterId::LanternKeeper, 42);
    if (!reach(camp, NodeType::Rest)) {
        expect(false, "reach camp");
        return;
    }
    const int hp = camp.run().hp();
    const int preview = camp.restHealAmount();
    expect(preview > 0 && camp.rest() && camp.run().hp() == hp + preview && !camp.rest() &&
               !camp.leaveRoom() && camp.restHealAmount() == 0,
           "camp preview and one-time heal agree");
    GameSession leaveCamp(CharacterId::LanternKeeper, 42);
    expect(reach(leaveCamp, NodeType::Rest) && leaveCamp.leaveRoom() && !leaveCamp.rest() &&
               leaveCamp.run().hp() == hp,
           "leave camp without healing");
}

// 真实战败和首领胜利都要停在终局。仅进入首领节点不能提前通关。
void testSessionEndings() {
    GameSession s(CharacterId::LanternKeeper, 42);
    if (!reach(s, NodeType::Battle) || s.map().available().empty()) {
        expect(false, "start defeat case");
        return;
    }
    for (int i = 0; i < 50 && !s.battle().finished(); ++i) {
        s.submit(0, sbire::EndTurn{});
    }
    expect(s.phase() == RunPhase::Defeat && !GameSessionTestAccess::settle(s) && !s.rest() &&
               !s.claimRelic("ash_charm") && s.run().hp() == 0 &&
               !s.enterNode(s.map().available().front()),
           "death cannot be undone by room commands");
    GameSession bossRun(CharacterId::LanternKeeper, 42);
    expect(reach(bossRun, NodeType::Boss) &&
               bossRun.map().node(bossRun.map().bossNodeId()).visited &&
               bossRun.phase() == RunPhase::Battle && winBattle(bossRun) &&
               bossRun.phase() == RunPhase::Victory && !GameSessionTestAccess::settle(bossRun) &&
               !bossRun.skipCardReward() && bossRun.cardRewards().empty() &&
               bossRun.relicRewards().empty(),
           "boss win ends run without rewards");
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
// 图形入口与真实战斗一起跑，不要求创建窗口。
void testLocalPort() {
    using namespace sbire;
    using namespace sbire::play;
    LocalGamePort local(CharacterId::LanternKeeper, 42);
    IGamePort& port = local;
    auto submit = [&](GameAction action) { return port.submit(action) == Receipt::Accepted; };
    const auto& v = port.view();
    expect(!v.team() && v.node == -1 && v.available.size() == 1, "one local seat");
    const auto mapDeck = v.ownDeck;
    expect(mapDeck == characterDef(CharacterId::LanternKeeper).startingDeck, "solo map deck");
    expect(!submit(Rest{0}) && !submit(ChooseNode{-1}) && v.revision == 1,
           "rejected commands do not move the map");
    expect(submit(ChooseNode{v.available.at(0)}) && submit(ChooseNode{v.available.at(0)}) &&
               v.stage == Stage::Battle && v.route.size() == 2,
           "local start and battle through shared actions");
    expect(v.ownDeck == mapDeck && v.hand.size() < mapDeck.size(), "run deck separate from hand");
    BattlePlayback playback;
    playback.start(v);
    const auto initial = v;
    std::vector<int> tokens;
    int cost = 0;
    for (const auto& h : initial.hand) {
        const auto* card = CardLibrary::info(h.id);
        if (!card->affordable(v.me().energy))
            continue;
        const auto target = card->target == TargetType::Enemy ? "enemy_0" : "";
        expect(submit(PlayCard{h.token, target}), "accept current token");
        expect(!submit(PlayCard{h.token, target}), "reject replay without a new step");
        tokens.push_back(h.token);
        cost += card->cost;
        if (tokens.size() == 2)
            break;
    }
    expect(v.me().energy == initial.me().energy - cost && v.me().played == 2 &&
               playback.displayed().me().played == 0,
           "input advances independently of playback");
    expect(submit(EndTurn{}) && v.turn == initial.turn + 1, "turn does not wait for drawing");
    const auto update = port.poll();
    expect(update.steps.size() == 3 && port.poll().steps.empty(), "drain once");
    if (update.steps.size() != 3 || tokens.size() != 2)
        return;
    for (int i = 0; i < 3; ++i) {
        const auto& step = update.steps[i];
        expect(step.seq == initial.revision + i + 1 && !step.newLogLines.empty(),
               "ordered versions and incremental log");
        if (i < 2)
            expect(step.card() && step.card()->handToken == tokens[i],
                   "fly the exact card that was drawn");
        else
            expect(!step.card() && step.events.front().kind == BattleEventKind::Enemy,
                   "enemy turn follows both cards");
        expect(playback.push(step) && !playback.push(step), "ignore duplicate playback");
    }
    // 模拟客机在一次 poll 内依次收到载入完成与对方首张牌。
    auto loading = initial;
    loading.stage = Stage::Loading;
    loading.turn = 0;
    --loading.revision;
    BattlePlayback joined;
    joined.start(loading);
    expect(joined.push(update.steps.front()) && joined.displayed().stage == Stage::Battle &&
               joined.displayed().turn == initial.turn && joined.displayed().me().played == 0,
           "loading barrier and first card may arrive in the same poll");
    auto stale = update.steps.back();
    ++stale.seq;
    ++stale.node;
    expect(!playback.push(stale) && !playback.push(update.steps.front()),
           "wrong node or older step cannot re-enter");
    expect(playback.displayed().log == initial.log, "no future combat log visible");
    playback.advance();
    expect(playback.displayed().me().played == 1 && playback.displayed().turn == initial.turn,
           "first card presented alone");
    playback.advance();
    expect(playback.displayed().me().played == 2 && playback.displayed().turn == initial.turn,
           "second card precedes enemy turn");
    playback.advance();
    playback.advance();
    expect(playback.displayed().turn == v.turn && playback.displayed().log == v.log &&
               playback.waiting().empty() && !playback.push(update.steps.back()),
           "empty and repeated advances are harmless");
    while (v.stage == Stage::Battle && v.turn < 100) {
        if (!submit(EndTurn{}))
            break;
        const auto last = port.poll();
        if (terminal(v.stage))
            expect(last.steps.size() == 1 && last.steps.front().viewAfter.players[0].hp == 0 &&
                       !last.steps.front().viewAfter.enemies.empty() && v.enemies.empty(),
                   "show final combat board even after entering result");
    }
    expect(v.stage == Stage::Defeat && v.me().hp == 0 && !submit(EndTurn{}),
           "local port settles defeat without owner intervention");
}

void testSharedRooms() {
    using namespace sbire;
    rooms::Party team(2);
    team[0].setHp(40);
    team[1].setHp(25);
    Picks picks;
    picks.bySeat[0] = 0;
    picks.bySeat[1] = 0;
    std::string notice;
    rooms::rest(team, picks, notice);
    expect(team[0].hp() == team[0].maxHp() && team[1].hp() == 25,
           "two players may heal the same target and cannot overheal");
    picks.bySeat[0] = -1;
    picks.bySeat[1] = 1;
    const auto preview = team[1].restHealAmount();
    rooms::rest(team, picks, notice);
    expect(team[1].hp() == 25 + preview, "skip and heal use the same preview");

    // 乙的无效内容故意安排在甲已成功加牌、抽取精英遗物之后。
    CardRoom cards;
    cards.offers[0] = {"strike"};
    cards.offers[1] = {"missing_card"};
    cards.picks.bySeat = {0, 0};
    rooms::RewardRngs rewards{Rng(1), Rng(2)};
    auto saved = rewards;
    const auto deck = team[0].deck(), relics = team[0].relics();
    const auto prior = notice;
    expect(!rooms::awardCards(team, cards, true, rewards, notice) && team[0].deck() == deck &&
               team[0].relics() == relics && rewards[0].engine() == saved[0].engine() &&
               notice == prior,
           "no partial rewards, message or RNG advancement on second-seat failure");
    TreasureRoom chest;
    chest.pool = {"missing_relic", "missing_relic"};
    chest.picks.bySeat = {0, 0};
    Rng draws(123);
    auto savedDraws = draws;
    expect(!rooms::awardTreasure(team, chest, draws, notice) && team[0].relics() == relics &&
               draws.engine() == savedDraws.engine() && notice == prior,
           "failed collision does not consume the shared draw");
    chest.pool = rooms::offerRelics(team, 1, draws);
    const auto total = team[0].relics().size() + team[1].relics().size();
    expect(rooms::awardTreasure(team, chest, draws, notice) &&
               team[0].relics().size() + team[1].relics().size() == total + 1,
           "single shared relic is granted to exactly one owner");

    GameSession game(CharacterId::LanternKeeper, CharacterId::AshDancer, 1);
    const int node = game.map().available().front();
    expect(!game.submit(-1, ChooseNode{node}).ok && !game.submit(2, ChooseNode{node}).ok &&
               game.submit(0, ChooseNode{node}).ok && !game.submit(0, ChooseNode{node}).ok &&
               !game.submit(1, ChooseNode{-1}).ok && game.map().route().size() == 1 &&
               game.selection(0) == node && !game.selection(1),
           "one confirmed vote survives rejection");
    expect(game.submit(1, ChooseNode{node}).ok && !game.selection(0) && !game.selection(1) &&
               game.map().route().back() == node,
           "switching rooms discards all votes");
    const auto a = play::makeView(game, 0);
    const auto b = play::makeView(game, 1);
    expect(a.hand.size() == b.hand.size() && a.other().draw == 0 && b.other().draw == 0 &&
               a.hand.front().token != b.hand.front().token &&
               !game.submit(0, PlayCard{b.hand.front().token, "enemy_0"}).ok,
           "seat-specific projection and action validation");
}

void testConsoleIsolation() {
    GameSession gui(CharacterId::LanternKeeper, 42);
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
               gui.run().battlesWon() == 0,
           "CLI does not touch another active session");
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
    testLocalPort();
    testSharedRooms();
    testConsoleIsolation();

    if (g_failures == 0) {
        std::cout << "All run tests passed.\n";
        return 0;
    }
    std::cerr << g_failures << " test(s) failed.\n";
    return 1;
}
