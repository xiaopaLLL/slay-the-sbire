#include <iostream>
#include <string>

#include "core/Actor.h"
#include "core/BattleEngine.h"
#include "core/Card.h"

namespace {

int g_failures = 0;

void expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        ++g_failures;
    }
}

int findCard(const ember::BattleEngine& engine, const std::string& id) {
    const auto& hand = engine.state().deck().hand();
    for (int i = 0; i < static_cast<int>(hand.size()); ++i) {
        if (hand[i] && hand[i]->id() == id) {
            return i;
        }
    }
    return -1;
}

void testDamageRespectsBlock() {
    ember::Actor actor("target", 30);
    actor.gainBlock(6);
    const int dealt = actor.takeDamage(10);
    expect(dealt == 4, "damage should be reduced by block");
    expect(actor.block() == 0, "block should be consumed");
    expect(actor.hp() == 26, "hp should drop by 4");
}

void testPoisonIgnoresBlock() {
    ember::Actor actor("target", 30);
    actor.gainBlock(10);
    actor.addStatus(ember::StatusType::Poison, 5);
    actor.tickPoison();
    expect(actor.hp() == 25, "poison should ignore block");
    expect(actor.block() == 10, "poison should not consume block");
    expect(actor.status(ember::StatusType::Poison) == 4, "poison stack should decay");
}

void testPlayCardSpendsEnergyAndDamagesEnemy() {
    ember::BattleEngine engine;
    engine.start(42);

    const int strike = findCard(engine, "strike");
    expect(strike >= 0, "opening hand should contain strike");
    if (strike < 0) {
        return;
    }

    const int hpBefore = engine.state().enemy().hp();
    const auto result = engine.playCard(strike, "enemy");
    expect(result.ok, "playing strike should succeed");
    expect(engine.state().enemy().hp() == hpBefore - 6, "strike deals 6");
    expect(engine.state().energy() == 2, "strike costs 1 energy");
}

void testInvalidTargetDoesNotSpendEnergy() {
    ember::BattleEngine engine;
    engine.start(42);

    const int strike = findCard(engine, "strike");
    expect(strike >= 0, "opening hand should contain strike");
    if (strike < 0) {
        return;
    }

    const int handBefore = engine.state().deck().handSize();
    const auto result = engine.playCard(strike, "missing-target");
    expect(!result.ok, "invalid target should be rejected");
    expect(engine.state().energy() == 3, "rejected card should not spend energy");
    expect(engine.state().enemy().hp() == 44, "rejected card should not damage");
    expect(engine.state().deck().handSize() == handBefore,
           "rejected card should stay in hand");
}

void testNotEnoughEnergyKeepsCard() {
    ember::BattleEngine engine;
    engine.start(42);

    // 连续打出三张 1 费牌，把能量用完。
    for (int i = 0; i < 3; ++i) {
        const auto played = engine.playCard(0, "enemy");
        expect(played.ok, "first three 1-cost cards should be playable");
    }
    expect(engine.state().energy() == 0, "energy should be exhausted");

    const int handBefore = engine.state().deck().handSize();
    const auto result = engine.playCard(0, "enemy");
    expect(!result.ok, "card should be rejected without energy");
    expect(engine.state().deck().handSize() == handBefore,
           "rejected card should stay in hand");
    expect(engine.state().energy() == 0, "energy should stay zero");
}

void testEndTurnLetsEnemyAct() {
    ember::BattleEngine engine;
    engine.start(7);
    const int hpBefore = engine.state().player().hp();
    const auto result = engine.endTurn();
    expect(result.ok, "end turn should succeed");
    expect(engine.state().player().hp() == hpBefore - 7, "enemy hits for 7");
    expect(engine.state().turn() == 2, "turn should advance");
    expect(engine.state().energy() == 3, "energy resets next turn");
}

}  // namespace

int main() {
    testDamageRespectsBlock();
    testPoisonIgnoresBlock();
    testPlayCardSpendsEnergyAndDamagesEnemy();
    testInvalidTargetDoesNotSpendEnergy();
    testNotEnoughEnergyKeepsCard();
    testEndTurnLetsEnemyAct();

    if (g_failures == 0) {
        std::cout << "All battle tests passed.\n";
        return 0;
    }
    std::cerr << g_failures << " test(s) failed.\n";
    return 1;
}
