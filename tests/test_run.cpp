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
    expect(keeper.resourceKey == "lantern_keeper", "keeper resourceKey");
    expect(sbire::characterResourceKey(sbire::CharacterId::LanternKeeper) == "lantern_keeper",
           "characterResourceKey helper");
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
    sbire::RunMap map = sbire::RunMap::generate();
    expect(map.nodes().size() == 5, "map should have 5 nodes");
    expect(map.bossNodeId() == 4, "boss node id");

    auto start = map.available();
    expect(start.size() == 1, "straight line has one start node");
    expect(map.canEnter(0), "start node is reachable");

    map.enter(0);
    expect(map.currentNode() == 0, "current node is 0");
    auto row1 = map.available();
    expect(row1.size() == 1 && row1.front() == 1, "node 0 leads to node 1");

    map.enter(1);
    auto row2 = map.available();
    expect(row2.size() == 1 && row2.front() == 2, "node 1 leads to node 2");

    map.enter(2);
    auto row3 = map.available();
    expect(row3.size() == 1 && row3.front() == 3, "node 2 leads to node 3");

    map.enter(3);
    auto row4 = map.available();
    expect(row4.size() == 1 && row4.front() == 4, "node 3 leads to boss");

    map.enter(4);
    expect(map.bossVisited(), "boss becomes visited after entering");
    expect(map.available().empty(), "no nodes after boss");

    expect(!map.canEnter(0), "cannot go back to a visited node");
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
