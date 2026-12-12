// =============================================================================
// 文件：tests/test_run.cpp
// 职责：关卡流程与内容库测试。
// 说明：覆盖角色、卡牌奖励池、RunState、RunMap、Encounter、BattleBuilder。
// 调用关系：链接 core + data + run；不依赖 Cocos2d-x。
// =============================================================================

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <set>
#include <string>
#include <vector>

#include "core/BattleEngine.h"
#include "core/Card.h"
#include "core/Rng.h"
#include "data/CardLibrary.h"
#include "data/CharacterLibrary.h"
#include "data/RelicLibrary.h"
#include "run/BattleBuilder.h"
#include "run/Encounter.h"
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
    expect(characters.size() == 1, "there should be 1 playable character");

    const auto& keeper = sbire::characterDef(sbire::CharacterId::LanternKeeper);
    expect(keeper.name == "守灯人", "keeper name");
    expect(keeper.startingDeck.size() == 10, "keeper starts with 10 cards");
    expect(keeper.startingRelic == "ember_lamp", "keeper starts with 余烬灯");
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
}

void testRunState() {
    sbire::RunState run;
    expect(run.character() == sbire::CharacterId::LanternKeeper, "default character");
    expect(run.maxHp() == 70, "keeper starts with 70 max hp");
    expect(run.hp() == 70, "keeper starts at full hp");
    expect(run.deck().size() == 10, "starting deck should have 10 cards");
    expect(run.relics().size() == 1, "keeper starts with one relic");
    expect(run.hasRelic("ember_lamp"), "keeper starts with 余烬灯");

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

    run.setHp(20);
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
    const auto battle = sbire::rollEncounter(sbire::NodeType::Battle, rng);
    expect(!battle.elite && !battle.boss, "normal battle is not elite/boss");
    expect(battle.enemies.size() == 2, "normal battle has two enemies");
    expect(battle.enemies[0].id == "ash_wolf" || battle.enemies[0].id == "corrupt_vine",
           "normal battle uses normal enemies");

    const auto elite = sbire::rollEncounter(sbire::NodeType::Elite, rng);
    expect(elite.elite, "elite encounter is marked elite");
    expect(elite.enemies.size() == 2, "elite encounter has two enemies");
    expect(elite.enemies[0].hpBonus > 0, "elite has bonus hp");

    const auto boss = sbire::rollEncounter(sbire::NodeType::Boss, rng);
    expect(boss.boss, "boss encounter is marked boss");
    expect(boss.enemies.size() == 1, "boss encounter has one boss");
    expect(boss.enemies[0].id == "ember_knight", "boss uses ember knight");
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

}  // namespace

// 测试入口：覆盖内容库、RunState、地图、遭遇和 BattleBuilder。
int main() {
    testCharacters();
    testCardLibrary();
    testRunState();
    testRunMap();
    testEncounters();
    testBattleSetup();

    if (g_failures == 0) {
        std::cout << "All run tests passed.\n";
        return 0;
    }
    std::cerr << g_failures << " test(s) failed.\n";
    return 1;
}
