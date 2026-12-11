#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "core/Actor.h"
#include "core/BattleEngine.h"
#include "core/Card.h"
#include "core/CardFactory.h"
#include "core/Enemy.h"
#include "data/EnemyLibrary.h"
#include "data/RelicLibrary.h"

namespace {

int g_failures = 0;

void expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        ++g_failures;
    }
}

sbire::BattleSetup makeSetup(sbire::CharacterId character, const std::string& enemyId,
                             const std::vector<std::string>& deck,
                             const std::vector<std::string>& relics, int seed = 42) {
    sbire::BattleSetup setup;
    setup.character = character;
    setup.playerName = "测试角色";
    setup.playerMaxHp = 70;
    setup.playerHp = 70;
    setup.enemies.push_back(sbire::createEnemy(enemyId, "enemy_0"));
    setup.seed = static_cast<std::uint32_t>(seed);
    for (const auto& id : deck) {
        setup.deck.push_back(sbire::createCard(id));
    }
    for (const auto& id : relics) {
        setup.relics.push_back(sbire::createRelic(id));
    }
    return setup;
}

int findCard(const sbire::BattleEngine& engine, const std::string& id) {
    const auto& hand = engine.state().deck().hand();
    for (int i = 0; i < static_cast<int>(hand.size()); ++i) {
        if (hand[i] && hand[i]->id() == id) {
            return i;
        }
    }
    return -1;
}

sbire::Enemy& firstEnemy(sbire::BattleEngine& engine) {
    return *engine.state().enemies().front();
}

void testDamageRespectsBlock() {
    sbire::Actor actor("target", 30);
    actor.gainBlock(6);
    const int dealt = actor.takeDamage(10);
    expect(dealt == 4, "damage should be reduced by block");
    expect(actor.block() == 0, "block should be consumed");
    expect(actor.hp() == 26, "hp should drop by 4");
}

void testPoisonIgnoresBlock() {
    sbire::Actor actor("target", 30);
    actor.gainBlock(10);
    actor.addStatus(sbire::StatusType::Poison, 5);
    actor.tickPoison();
    expect(actor.hp() == 25, "poison should ignore block");
    expect(actor.block() == 10, "poison should not consume block");
    expect(actor.status(sbire::StatusType::Poison) == 4, "poison stack should decay");
}

void testPlayCardSpendsEnergyAndDamagesEnemy() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                           {"strike", "strike", "strike", "strike", "strike"}, {}));

    const int strike = findCard(engine, "strike");
    expect(strike >= 0, "opening hand should contain strike");
    if (strike < 0) {
        return;
    }

    const int hpBefore = firstEnemy(engine).hp();
    const auto result = engine.playCard(strike, "enemy_0");
    expect(result.ok, "playing strike should succeed");
    expect(firstEnemy(engine).hp() == hpBefore - 6, "strike deals 6");
    expect(engine.state().energy() == 2, "strike costs 1 energy");
}

void testInvalidTargetDoesNotSpendEnergy() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                           {"strike", "strike", "strike", "strike", "strike"}, {}));

    const int strike = findCard(engine, "strike");
    expect(strike >= 0, "opening hand should contain strike");
    if (strike < 0) {
        return;
    }

    const int handBefore = engine.state().deck().handSize();
    const auto result = engine.playCard(strike, "missing-target");
    expect(!result.ok, "invalid target should be rejected");
    expect(engine.state().energy() == 3, "rejected card should not spend energy");
    expect(firstEnemy(engine).hp() == 44, "rejected card should not damage");
    expect(engine.state().deck().handSize() == handBefore, "rejected card should stay in hand");
}

void testNotEnoughEnergyKeepsCard() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                           {"strike", "strike", "strike", "strike", "strike"}, {}));

    for (int i = 0; i < 3; ++i) {
        const auto played = engine.playCard(0, "enemy_0");
        expect(played.ok, "first three 1-cost cards should be playable");
    }
    expect(engine.state().energy() == 0, "energy should be exhausted");

    const int handBefore = engine.state().deck().handSize();
    const auto result = engine.playCard(0, "enemy_0");
    expect(!result.ok, "card should be rejected without energy");
    expect(engine.state().deck().handSize() == handBefore, "rejected card should stay in hand");
    expect(engine.state().energy() == 0, "energy should stay zero");
}

void testEndTurnLetsEnemyAct() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                           {"strike", "strike", "strike", "strike", "strike"}, {}, 7));

    const int hpBefore = engine.state().player().hp();
    const auto result = engine.endTurn();
    expect(result.ok, "end turn should succeed");
    expect(engine.state().player().hp() == hpBefore - 7, "ash wolf hits for 7");
    expect(engine.state().turn() == 2, "turn should advance");
    expect(engine.state().energy() == 3, "energy resets next turn");
}

void testEnemyIntentChangesWithPlayerBlock() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                           {"defend", "defend", "defend", "defend", "defend"}, {}));

    expect(firstEnemy(engine).intent().label == "撕咬", "wolf starts with 撕咬");
    expect(engine.playCard(0, "enemy_0").ok, "first defend should play");
    expect(firstEnemy(engine).intent().damage == 7, "5 block does not trigger 破甲");

    expect(engine.playCard(0, "enemy_0").ok, "second defend should play");
    expect(engine.state().player().block() == 10, "two defends give 10 block");
    expect(firstEnemy(engine).intent().label == "破甲",
           "intent should switch to 破甲 when block >= 6");
    expect(firstEnemy(engine).intent().damage == 9, "破甲 deals 9");
}

void testBattleStartRelicGivesBlock() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                           {"strike", "strike", "strike", "strike", "strike"}, {"ember_lamp"}));
    expect(engine.state().player().block() == 5, "余烬灯 gives 5 block at battle start");
}

void testTurnEndRelicDrawsCard() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                           {"strike", "strike", "strike", "strike", "strike", "defend", "defend",
                            "defend", "defend", "defend"},
                           {"clockwork_heart"}));
    engine.endTurn();
    expect(engine.state().deck().handSize() == 6, "发条心脏 draws 1, then next turn draws 5");
}

void testCardPlayedRelicAppliesPoison() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                           {"defend", "defend", "defend", "defend", "defend"}, {"poison_vial"}));
    expect(engine.playCard(0, "enemy_0").ok, "defend should play");
    expect(firstEnemy(engine).status(sbire::StatusType::Poison) == 1,
           "毒瓶 applies 1 poison after a skill card");
}

void testLanternKeeperKeepsHalfBlock() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                           {"defend", "defend", "defend", "defend", "defend"}, {}));
    engine.playCard(0, "enemy_0");
    engine.playCard(0, "enemy_0");
    engine.playCard(0, "enemy_0");
    expect(engine.state().player().block() == 15, "three defends give 15 block");
    expect(firstEnemy(engine).intent().label == "破甲", "high block makes the wolf use 破甲");

    engine.endTurn();
    expect(engine.state().player().hp() == 70, "15 block absorbs the 9 damage");
    expect(engine.state().turn() == 2, "next player turn");
    expect(engine.state().player().block() == 3, "守灯 keeps half of remaining 6 block");
}

void testDetonateConsumesPoison() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                           {"poison", "detonate", "strike", "strike", "strike"}, {}));

    const int poisonIndex = findCard(engine, "poison");
    expect(poisonIndex >= 0, "poison should be in hand");
    if (poisonIndex < 0) {
        return;
    }
    expect(engine.playCard(poisonIndex, "enemy_0").ok, "poison should play");
    expect(firstEnemy(engine).status(sbire::StatusType::Poison) == 5, "5 poison applied");

    const int detonateIndex = findCard(engine, "detonate");
    expect(detonateIndex >= 0, "detonate should be in hand");
    if (detonateIndex < 0) {
        return;
    }
    const int hpBefore = firstEnemy(engine).hp();
    expect(engine.playCard(detonateIndex, "enemy_0").ok, "detonate should play");
    expect(firstEnemy(engine).hp() == hpBefore - 12, "3 poison -> 12 damage");
    expect(firstEnemy(engine).status(sbire::StatusType::Poison) == 2,
           "3 poison stacks consumed");
}

void testPoisonTicksAtEndOfTurn() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                           {"poison", "strike", "strike", "strike", "strike"}, {}));
    const int poisonIndex = findCard(engine, "poison");
    expect(poisonIndex >= 0, "poison should be in hand");
    if (poisonIndex < 0) {
        return;
    }
    engine.playCard(poisonIndex, "enemy_0");
    const int enemyHp = firstEnemy(engine).hp();
    engine.endTurn();
    expect(firstEnemy(engine).hp() == enemyHp - 5, "enemy poison deals 5");
    expect(firstEnemy(engine).status(sbire::StatusType::Poison) == 4,
           "enemy poison decays to 4");
}

void testMultipleEnemiesTargetAndVictory() {
    sbire::BattleSetup setup;
    setup.character = sbire::CharacterId::LanternKeeper;
    setup.playerName = "测试角色";
    setup.playerMaxHp = 70;
    setup.playerHp = 70;
    setup.enemies.push_back(sbire::createEnemy("ash_wolf", "enemy_0", -40, 0));
    setup.enemies.push_back(sbire::createEnemy("corrupt_vine", "enemy_1", -48, 0));
    for (int i = 0; i < 5; ++i) {
        setup.deck.push_back(sbire::createCard("strike"));
    }

    sbire::BattleEngine engine;
    engine.start(std::move(setup));

    expect(engine.state().enemies().size() == 2, "battle should contain two enemies");
    expect(engine.state().aliveEnemies().size() == 2, "both enemies start alive");

    const int firstStrike = findCard(engine, "strike");
    expect(firstStrike >= 0, "first strike should be in hand");
    if (firstStrike < 0) {
        return;
    }
    expect(engine.playCard(firstStrike, "enemy_1").ok, "strike should hit enemy_1");
    expect(engine.state().enemy("enemy_1") != nullptr, "enemy_1 still exists");
    expect(engine.state().enemy("enemy_1")->alive() == false, "enemy_1 should be dead");
    expect(engine.state().phase() == sbire::BattlePhase::PlayerTurn,
           "battle continues while one enemy is alive");

    const int secondStrike = findCard(engine, "strike");
    expect(secondStrike >= 0, "second strike should be in hand");
    if (secondStrike < 0) {
        return;
    }
    expect(!engine.playCard(secondStrike, "enemy_1").ok,
           "dead enemy should not be a valid target");

    expect(engine.playCard(secondStrike, "enemy_0").ok, "strike should hit enemy_0");
    expect(engine.state().allEnemiesDead(), "all enemies should be dead");
    expect(engine.state().phase() == sbire::BattlePhase::Victory,
           "victory only after all enemies die");
}

}  // namespace

int main() {
    testDamageRespectsBlock();
    testPoisonIgnoresBlock();
    testPlayCardSpendsEnergyAndDamagesEnemy();
    testInvalidTargetDoesNotSpendEnergy();
    testNotEnoughEnergyKeepsCard();
    testEndTurnLetsEnemyAct();
    testEnemyIntentChangesWithPlayerBlock();
    testBattleStartRelicGivesBlock();
    testTurnEndRelicDrawsCard();
    testCardPlayedRelicAppliesPoison();
    testLanternKeeperKeepsHalfBlock();
    testDetonateConsumesPoison();
    testPoisonTicksAtEndOfTurn();
    testMultipleEnemiesTargetAndVictory();

    if (g_failures == 0) {
        std::cout << "All battle tests passed.\n";
        return 0;
    }
    std::cerr << g_failures << " test(s) failed.\n";
    return 1;
}
