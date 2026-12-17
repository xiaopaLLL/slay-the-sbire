// =============================================================================
// 文件：tests/test_battle.cpp
// 职责：单场战斗规则测试。
// 说明：覆盖伤害/护盾/中毒/出牌校验/遗物/角色机制/多敌人目标与胜负。
// 调用关系：链接 core + data；直接构造 BattleSetup 驱动 BattleEngine。
// =============================================================================

#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "core/Actor.h"
#include "core/BattleEngine.h"
#include "core/Card.h"
#include "core/CardFactory.h"
#include "core/CardPlayQueue.h"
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
    expect(engine.state().energy() == 2, "strike spends 1 energy immediately on enqueue");
    expect(engine.hasPendingPlays(), "strike should wait in play queue before resolution");
    expect(firstEnemy(engine).hp() == hpBefore, "enemy hp should not drop before resolution");

    const auto step = engine.resolveNextCard();
    expect(step.resolved, "resolveNextCard should resolve queued strike");
    expect(firstEnemy(engine).hp() == hpBefore - 6, "strike deals 6 after resolution");
    expect(!engine.hasPendingPlays(), "play queue should be empty after resolution");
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
    engine.flushPlayQueue();
    expect(firstEnemy(engine).intent().damage == 7, "5 block does not trigger 破甲");

    expect(engine.playCard(0, "enemy_0").ok, "second defend should play");
    engine.flushPlayQueue();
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

void testCinderBellRelic() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(sbire::CharacterId::AshDancer, "ash_wolf",
                           {"spark", "spark", "spark", "spark", "spark"}, {"cinder_bell"}));
    expect(engine.state().player().status(sbire::StatusType::Strength) == 1,
           "余烬铃 gives 1 strength at battle start");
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
    engine.flushPlayQueue();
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
    engine.flushPlayQueue();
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
    engine.flushPlayQueue();
    expect(firstEnemy(engine).status(sbire::StatusType::Poison) == 5, "5 poison applied");

    const int detonateIndex = findCard(engine, "detonate");
    expect(detonateIndex >= 0, "detonate should be in hand");
    if (detonateIndex < 0) {
        return;
    }
    const int hpBefore = firstEnemy(engine).hp();
    expect(engine.playCard(detonateIndex, "enemy_0").ok, "detonate should play");
    engine.flushPlayQueue();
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
    engine.flushPlayQueue();
    const int enemyHp = firstEnemy(engine).hp();
    engine.endTurn();
    expect(firstEnemy(engine).hp() == enemyHp - 5, "enemy poison deals 5");
    expect(firstEnemy(engine).status(sbire::StatusType::Poison) == 4,
           "enemy poison decays to 4");
}

void testCardPlayQueueDequeOperations() {
    sbire::CardPlayQueue queue;
    const auto strike = sbire::createCard("strike");
    const auto defend = sbire::createCard("defend");
    const auto poison = sbire::createCard("poison");

    const auto id1 = queue.enqueueBack(strike, "player", "enemy_0");
    const auto id2 = queue.enqueueBack(defend, "player", "enemy_0");
    const auto id3 = queue.enqueueFront(poison, "player", "enemy_0");
    expect(id1 < id2 && id2 < id3, "sequence ids should increase monotonically");
    expect(queue.size() == 3, "queue should hold 3 entries");
    expect(queue.peekFront() != nullptr && queue.peekFront()->card->id() == "poison",
           "enqueueFront should place card at front");

    sbire::CardPlayEntry first;
    expect(queue.popFront(first) && first.card->id() == "poison", "first popped should be poison");
    sbire::CardPlayEntry second;
    expect(queue.popFront(second) && second.card->id() == "strike",
           "second popped should be strike");

    const auto cleared = queue.clear();
    expect(cleared.size() == 1 && cleared[0].card->id() == "defend",
           "clear should return remaining entries");
    expect(queue.empty(), "queue should be empty after clear");
}

void testQueuedCardsResolveInFifoOrder() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                           {"poison", "detonate", "strike", "strike", "strike"}, {}));

    const int poisonIndex = findCard(engine, "poison");
    expect(poisonIndex >= 0, "poison should be in hand");
    if (poisonIndex < 0) {
        return;
    }
    expect(engine.playCard(poisonIndex, "enemy_0").ok, "poison should enqueue");

    const int detonateIndex = findCard(engine, "detonate");
    expect(detonateIndex >= 0, "detonate should be in hand");
    if (detonateIndex < 0) {
        return;
    }
    expect(engine.playCard(detonateIndex, "enemy_0").ok, "detonate should enqueue behind poison");
    expect(engine.playQueue().size() == 2, "queue should contain two cards");
    expect(engine.queueState() == sbire::CardPlayQueueState::Resolving,
           "queueState should report Resolving");
    expect(engine.state().deck().handSize() == 3, "both cards should leave hand immediately");
    expect(engine.state().deck().discardPileSize() == 0,
           "queued cards should not enter discard before resolution");
    expect(engine.state().energy() == 1, "both 1-cost cards should spend energy immediately");
    expect(firstEnemy(engine).status(sbire::StatusType::Poison) == 0,
           "poison should not apply before first step");

    const int hpBefore = firstEnemy(engine).hp();
    const auto step1 = engine.resolveNextCard();
    expect(step1.resolved && step1.card && step1.card->id() == "poison",
           "first step should resolve poison");
    expect(firstEnemy(engine).status(sbire::StatusType::Poison) == 5,
           "first step should apply 5 poison");
    expect(engine.state().deck().discardPileSize() == 1, "resolved card should move to discard");
    expect(engine.playQueue().size() == 1, "one card should remain in queue");

    const auto step2 = engine.resolveNextCard();
    expect(step2.resolved && step2.card && step2.card->id() == "detonate",
           "second step should resolve detonate");
    expect(firstEnemy(engine).hp() == hpBefore - 12,
           "detonate should see poison applied by earlier queued card");
    expect(firstEnemy(engine).status(sbire::StatusType::Poison) == 2,
           "3 poison stacks should be consumed");
    expect(engine.state().deck().discardPileSize() == 2, "both cards should be in discard");
    expect(engine.queueState() == sbire::CardPlayQueueState::Idle,
           "queueState should return to Idle");
}

void testDrawCardDoesNotBreakQueuedCards() {
    sbire::BattleEngine engine;
    // 7 张牌（3 疾行 + 3 斩击 + 1 防御）：起手抽 5 张必同时包含疾行与斩击，且抽牌堆剩 2 张可供疾行抽满。
    engine.start(makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                           {"quick_step", "quick_step", "quick_step", "strike", "strike", "strike",
                            "defend"},
                           {}));

    const int quickStepIndex = findCard(engine, "quick_step");
    const int strikeIndexBefore = findCard(engine, "strike");
    expect(quickStepIndex >= 0 && strikeIndexBefore >= 0,
           "opening hand should contain quick_step and strike");
    if (quickStepIndex < 0 || strikeIndexBefore < 0) {
        return;
    }

    expect(engine.playCard(quickStepIndex, "enemy_0").ok, "quick_step should enqueue");
    const int strikeIndex = findCard(engine, "strike");
    expect(strikeIndex >= 0, "strike should still be in hand after quick_step leaves");
    if (strikeIndex < 0) {
        return;
    }
    expect(engine.playCard(strikeIndex, "enemy_0").ok, "strike should enqueue behind quick_step");
    expect(engine.state().deck().handSize() == 3, "3 cards should remain in hand");

    const int hpBefore = firstEnemy(engine).hp();
    const auto step1 = engine.resolveNextCard();
    expect(step1.resolved && step1.card && step1.card->id() == "quick_step",
           "quick_step should resolve first");
    expect(engine.state().deck().handSize() == 5, "quick_step should draw 2 cards into hand");

    const auto step2 = engine.resolveNextCard();
    expect(step2.resolved && step2.card && step2.card->id() == "strike",
           "strike should still resolve cleanly despite hand changes");
    expect(firstEnemy(engine).hp() == hpBefore - 6, "queued strike should deal 6 damage");
}

void testBattleEndClearsRemainingQueuedCards() {
    sbire::BattleSetup setup = makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                                         {"strike", "defend", "defend", "strike", "strike"},
                                         {"poison_vial"});
    setup.enemies.clear();
    setup.enemies.push_back(sbire::createEnemy("ash_wolf", "enemy_0", -38, 0));  // 44 - 38 = 6 HP

    sbire::BattleEngine engine;
    engine.start(std::move(setup));

    const int strikeIndex = findCard(engine, "strike");
    expect(strikeIndex >= 0, "strike should be in hand");
    if (strikeIndex < 0) {
        return;
    }
    expect(engine.playCard(strikeIndex, "enemy_0").ok, "lethal strike should enqueue");

    const int defendIndex = findCard(engine, "defend");
    expect(defendIndex >= 0, "defend should be in hand");
    if (defendIndex < 0) {
        return;
    }
    expect(engine.playCard(defendIndex, "enemy_0").ok, "trailing defend should enqueue");
    expect(engine.playQueue().size() == 2, "two cards should be queued");

    const auto step = engine.resolveNextCard();
    expect(step.resolved && step.battleEnded, "first card should end the battle");
    expect(step.cancelledCount == 1, "remaining queued card should be cancelled on victory");
    expect(engine.state().phase() == sbire::BattlePhase::Victory, "battle should be Victory");
    expect(engine.playQueue().empty(), "queue should be empty after battle ends");
    expect(engine.state().player().block() == 0,
           "cancelled defend should not grant block after victory");
    expect(firstEnemy(engine).status(sbire::StatusType::Poison) == 0,
           "cancelled defend should not trigger poison_vial");
    expect(engine.state().deck().discardPileSize() == 2,
           "both resolved and cancelled cards should be accounted for in discard");
}

void testPendingEndTurnWaitsForQueueToFinish() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                           {"defend", "defend", "defend", "defend", "defend"}, {}, 7));

    expect(engine.playCard(0, "enemy_0").ok, "first defend should enqueue");
    expect(engine.playCard(0, "enemy_0").ok, "second defend should enqueue");
    expect(engine.endTurn().ok, "endTurn while queue non-empty should pend cleanly");
    expect(engine.hasPendingEndTurn(), "endTurn should be marked pending");
    expect(engine.queueState() == sbire::CardPlayQueueState::PendingEndTurn,
           "queueState should report PendingEndTurn");
    expect(engine.state().turn() == 1, "turn should not advance before queued cards resolve");
    expect(!engine.playCard(0, "enemy_0").ok, "cannot enqueue more cards after endTurn is pending");
    expect(!engine.endTurn().ok, "duplicate endTurn while pending should be rejected");

    const auto step1 = engine.resolveNextCard();
    expect(step1.resolved && !step1.endTurnExecuted, "step 1 should only resolve first defend");
    expect(engine.state().player().block() == 5, "first defend gives 5 block");
    expect(engine.state().turn() == 1, "still turn 1 after step 1");

    const auto step2 = engine.resolveNextCard();
    expect(step2.resolved && !step2.endTurnExecuted, "step 2 should resolve second defend");
    expect(engine.state().player().block() == 10, "second defend brings block to 10");
    expect(engine.state().turn() == 1, "still turn 1 before end turn step");

    const auto step3 = engine.resolveNextCard();
    expect(!step3.resolved && step3.endTurnExecuted,
           "step 3 should execute pending endTurn once queue is empty");
    expect(!engine.hasPendingEndTurn(), "pending endTurn flag should clear");
    expect(engine.state().turn() == 2, "turn should advance to 2");
    expect(engine.state().player().hp() == 70, "10 block should absorb ash wolf 9 damage 破甲");
    expect(engine.queueState() == sbire::CardPlayQueueState::Idle,
           "queueState should be Idle on new player turn");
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
    engine.flushPlayQueue();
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
    engine.flushPlayQueue();
    expect(engine.state().allEnemiesDead(), "all enemies should be dead");
    expect(engine.state().phase() == sbire::BattlePhase::Victory,
           "victory only after all enemies die");
}

void testQueuedCardRedirectsWhenTargetDiesMidQueue() {
    sbire::BattleSetup setup;
    setup.character = sbire::CharacterId::LanternKeeper;
    setup.playerName = "测试角色";
    setup.playerMaxHp = 70;
    setup.playerHp = 70;
    setup.enemies.push_back(sbire::createEnemy("ash_wolf", "enemy_0", -40, 0));     // 4 HP
    setup.enemies.push_back(sbire::createEnemy("corrupt_vine", "enemy_1", -30, 0)); // 22 HP
    for (int i = 0; i < 5; ++i) {
        setup.deck.push_back(sbire::createCard("strike"));
    }

    sbire::BattleEngine engine;
    engine.start(std::move(setup));

    // 两张斩击连续锁定 enemy_0：第一张斩杀 enemy_0，第二张结算时应自动转火存活的 enemy_1。
    expect(engine.playCard(0, "enemy_0").ok, "first strike should enqueue on enemy_0");
    expect(engine.playCard(0, "enemy_0").ok, "second strike should enqueue on enemy_0");

    const int enemy1HpBefore = engine.state().enemy("enemy_1")->hp();
    const auto step1 = engine.resolveNextCard();
    expect(step1.resolved && !step1.battleEnded, "first strike kills enemy_0 only");
    expect(!engine.state().enemy("enemy_0")->alive(), "enemy_0 should be dead");

    const auto step2 = engine.resolveNextCard();
    expect(step2.resolved && step2.targetId == "enemy_1",
           "second strike should redirect to surviving enemy_1");
    expect(engine.state().enemy("enemy_1")->hp() == enemy1HpBefore - 6,
           "redirected strike should damage enemy_1");
}

void testCardsExposeDefaultAssetPaths() {
    const auto ids = sbire::allCardIds();
    expect(!ids.empty(), "card factory should expose card ids");
    for (const auto& id : ids) {
        const auto card = sbire::createCard(id);
        expect(card != nullptr, "allCardIds entry should be creatable: " + id);
        if (!card) {
            continue;
        }
        expect(card->hasImage(), "card should have image path: " + id);
        expect(card->hasSound(), "card should have sound path: " + id);
        expect(card->imagePath() == sbire::defaultCardImagePath(id),
               "card imagePath should match convention: " + id);
        expect(card->soundPath() == sbire::defaultCardSoundPath(id),
               "card soundPath should match convention: " + id);
    }

    sbire::CardDef customDef;
    customDef.id = "custom_card";
    customDef.name = "自定义牌";
    customDef.imagePath = "images/cards/custom.png";
    customDef.soundPath = "audio/cards/custom.ogg";
    sbire::Card customCard(std::move(customDef));
    expect(customCard.imagePath() == "images/cards/custom.png",
           "custom CardDef imagePath should be preserved");
    expect(customCard.soundPath() == "audio/cards/custom.ogg",
           "custom CardDef soundPath should be preserved");
}

void testAshDancerCombo() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(sbire::CharacterId::AshDancer, "ash_wolf",
                           {"spark", "spark", "spark", "spark", "spark"}, {}));

    for (int i = 0; i < 3; ++i) {
        const auto result = engine.playCard(0, "enemy_0");
        expect(result.ok, "spark should be playable");
        engine.resolveNextCard();
    }

    // 3 张星火 = 9 伤害，第 3 张触发连击 +3，总计 12。
    expect(firstEnemy(engine).hp() == 32, "third card triggers 3 damage combo");
}

void testEnemyTemplateIds() {
    const std::vector<std::string> ids = {
        "ash_wolf",      "corrupt_vine", "ember_knight", "cinder_hound", "ash_moth",
        "slag_sentinel", "ember_stoker", "chain_penitent", "mirror_wraith", "lamp_eater",
    };
    for (const auto& id : ids) {
        const auto enemy = sbire::createEnemy(id, "enemy_0");
        expect(enemy != nullptr, id + " should be creatable");
        expect(enemy && enemy->templateId() == id, id + " should expose templateId");
    }
}

}  // namespace

// 测试入口：依次执行规则用例；任意 expect 失败都会让进程返回 1。
int main() {
    testDamageRespectsBlock();
    testPoisonIgnoresBlock();
    testPlayCardSpendsEnergyAndDamagesEnemy();
    testInvalidTargetDoesNotSpendEnergy();
    testNotEnoughEnergyKeepsCard();
    testEndTurnLetsEnemyAct();
    testEnemyIntentChangesWithPlayerBlock();
    testAshDancerCombo();
    testBattleStartRelicGivesBlock();
    testCinderBellRelic();
    testTurnEndRelicDrawsCard();
    testCardPlayedRelicAppliesPoison();
    testLanternKeeperKeepsHalfBlock();
    testDetonateConsumesPoison();
    testPoisonTicksAtEndOfTurn();
    testCardPlayQueueDequeOperations();
    testQueuedCardsResolveInFifoOrder();
    testDrawCardDoesNotBreakQueuedCards();
    testBattleEndClearsRemainingQueuedCards();
    testPendingEndTurnWaitsForQueueToFinish();
    testMultipleEnemiesTargetAndVictory();
    testQueuedCardRedirectsWhenTargetDiesMidQueue();
    testCardsExposeDefaultAssetPaths();
    testEnemyTemplateIds();

    if (g_failures == 0) {
        std::cout << "All battle tests passed.\n";
        return 0;
    }
    std::cerr << g_failures << " test(s) failed.\n";
    return 1;
}
