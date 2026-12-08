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
    const auto& characters = ember::allCharacters();
    expect(characters.size() == 1, "there should be 1 playable character");

    const auto& keeper = ember::characterDef(ember::CharacterId::LanternKeeper);
    expect(keeper.name == "守灯人", "keeper name");
    expect(keeper.startingDeck.size() == 10, "keeper starts with 10 cards");
    expect(keeper.startingRelic == "ember_lamp", "keeper starts with 余烬灯");
}

void testCardLibrary() {
    auto strike = ember::CardLibrary::create("strike");
    expect(strike != nullptr, "strike should exist");
    if (strike) {
        expect(strike->name() == "斩击", "strike name should be 斩击");
        expect(strike->cost() == 1, "strike should cost 1");
    }

    expect(ember::CardLibrary::create("not_a_card") == nullptr,
           "unknown card should return nullptr");

    ember::Rng rng(42);
    const auto choices =
        ember::CardLibrary::rewardChoices(rng, ember::CharacterId::LanternKeeper, 3);
    expect(choices.size() == 3, "reward should offer 3 cards");
    expect(std::set<std::string>(choices.begin(), choices.end()).size() == 3,
           "reward cards should be unique");

    const auto pool = ember::CardLibrary::rewardPool(ember::CharacterId::LanternKeeper);
    for (const auto& id : choices) {
        expect(std::set<std::string>(pool.begin(), pool.end()).count(id) == 1,
               "reward should come from the character pool");
    }
}

void testRunState() {
    ember::RunState run;
    expect(run.character() == ember::CharacterId::LanternKeeper, "default character");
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
    ember::RunMap map = ember::RunMap::generate();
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
    ember::Rng rng(7);
    const auto battle = ember::rollEncounter(ember::NodeType::Battle, rng);
    expect(!battle.elite && !battle.boss, "normal battle is not elite/boss");
    expect(battle.enemyId == "ash_wolf" || battle.enemyId == "corrupt_vine",
           "normal battle uses a normal enemy");

    const auto elite = ember::rollEncounter(ember::NodeType::Elite, rng);
    expect(elite.elite, "elite encounter is marked elite");
    expect(elite.hpBonus > 0, "elite has bonus hp");

    const auto boss = ember::rollEncounter(ember::NodeType::Boss, rng);
    expect(boss.boss, "boss encounter is marked boss");
    expect(boss.enemyId == "ember_knight", "boss uses ember knight");
}

void testBattleSetup() {
    ember::RunState run;
    run.setHp(40);

    ember::Encounter encounter;
    encounter.name = "灰烬狼";
    encounter.enemyId = "ash_wolf";

    ember::BattleSetup setup = ember::makeBattleSetup(run, encounter, 99);
    expect(setup.character == run.character(), "setup keeps character");
    expect(setup.playerMaxHp == run.maxHp(), "setup keeps max hp");
    expect(setup.playerHp == 40, "setup keeps current hp");
    expect(setup.deck.size() == run.deck().size(), "setup copies the deck");
    expect(setup.enemy != nullptr, "setup creates an enemy");
    expect(setup.enemy && setup.enemy->name() == "灰烬狼", "setup enemy name");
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
