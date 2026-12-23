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
#include "core/Enemy.h"
#include "data/CardLibrary.h"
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
        setup.deck.push_back(sbire::CardLibrary::create(id));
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

const sbire::Enemy& firstEnemy(const sbire::BattleEngine& engine) {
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
    const auto result = engine.playCard(0, strike, "enemy_0");
    expect(result.ok, "playing strike should succeed");
    expect(engine.state().energy() == 2 && firstEnemy(engine).hp() == hpBefore - 6 &&
               engine.state().deck().discardPileSize() == 1,
           "a single call pays, hits and moves the card to discard");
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
    const auto result = engine.playCard(0, strike, "missing-target");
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
        const auto played = engine.playCard(0, 0, "enemy_0");
        expect(played.ok, "first three 1-cost cards should be playable");
    }
    expect(engine.state().energy() == 0, "energy should be exhausted");

    const int handBefore = engine.state().deck().handSize();
    const auto result = engine.playCard(0, 0, "enemy_0");
    expect(!result.ok, "card should be rejected without energy");
    expect(engine.state().deck().handSize() == handBefore, "rejected card should stay in hand");
    expect(engine.state().energy() == 0, "energy should stay zero");
}

void testEndTurnLetsEnemyAct() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                           {"strike", "strike", "strike", "strike", "strike"}, {}, 7));

    const int hpBefore = engine.state().player().hp();
    const auto result = engine.setEnded(0, true);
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
    expect(engine.playCard(0, 0, "enemy_0").ok, "first defend should play");
    expect(firstEnemy(engine).intent().damage == 7, "5 block does not trigger 破甲");

    expect(engine.playCard(0, 0, "enemy_0").ok, "second defend should play");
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
    engine.setEnded(0, true);
    expect(engine.state().deck().handSize() == 6, "发条心脏 draws 1, then next turn draws 5");
}

void testCardPlayedRelicAppliesPoison() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                           {"defend", "defend", "defend", "defend", "defend"}, {"poison_vial"}));
    expect(engine.playCard(0, 0, "enemy_0").ok, "defend should play");
    expect(firstEnemy(engine).status(sbire::StatusType::Poison) == 1,
           "毒瓶 applies 1 poison after a skill card");
}

void testLanternKeeperKeepsHalfBlock() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                           {"defend", "defend", "defend", "defend", "defend"}, {}));
    engine.playCard(0, 0, "enemy_0");
    engine.playCard(0, 0, "enemy_0");
    engine.playCard(0, 0, "enemy_0");
    expect(engine.state().player().block() == 15, "three defends give 15 block");
    expect(firstEnemy(engine).intent().label == "破甲", "high block makes the wolf use 破甲");

    engine.setEnded(0, true);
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
    expect(engine.playCard(0, poisonIndex, "enemy_0").ok, "poison should play");
    expect(firstEnemy(engine).status(sbire::StatusType::Poison) == 5, "5 poison applied");

    const int detonateIndex = findCard(engine, "detonate");
    expect(detonateIndex >= 0, "detonate should be in hand");
    if (detonateIndex < 0) {
        return;
    }
    const int hpBefore = firstEnemy(engine).hp();
    expect(engine.playCard(0, detonateIndex, "enemy_0").ok, "detonate should play");
    expect(firstEnemy(engine).hp() == hpBefore - 12, "3 poison -> 12 damage");
    expect(firstEnemy(engine).status(sbire::StatusType::Poison) == 2, "3 poison stacks consumed");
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
    engine.playCard(0, poisonIndex, "enemy_0");
    const int enemyHp = firstEnemy(engine).hp();
    engine.setEnded(0, true);
    expect(firstEnemy(engine).hp() == enemyHp - 5, "enemy poison deals 5");
    expect(firstEnemy(engine).status(sbire::StatusType::Poison) == 4, "enemy poison decays to 4");
}

// 连续提交必须读取前一张牌已经造成的状态变化。
void testImmediateActions() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                           {"poison", "detonate", "strike", "strike", "strike"}, {}));
    const auto& state = engine.state();
    const int before = firstEnemy(engine).hp();
    expect(engine.playCard(0, findCard(engine, "poison"), "enemy_0").ok &&
               firstEnemy(engine).status(sbire::StatusType::Poison) == 5,
           "poison applied on submission");
    expect(engine.playCard(0, findCard(engine, "detonate"), "enemy_0").ok &&
               firstEnemy(engine).status(sbire::StatusType::Poison) == 2 &&
               firstEnemy(engine).hp() == before - 12 && state.deck().discardPileSize() == 2 &&
               state.deck().handSize() == 3 && state.energy() == 1,
           "detonate consumes poison from the previous action");
    expect(!engine.setEnded(0, false).ok && engine.setEnded(0, true).ok && state.turn() == 2 &&
               state.energy() == 3 && !state.participant(0).ended,
           "single player end advances exactly one round");
}

void testDrawDuringContinuousPlay() {
    sbire::BattleEngine engine;
    engine.start(makeSetup(
        sbire::CharacterId::LanternKeeper, "ash_wolf",
        {"quick_step", "quick_step", "quick_step", "strike", "strike", "strike", "defend"}, {}));
    const auto& deck = engine.state().deck();
    const int token = deck.tokenAt(0, findCard(engine, "strike"));
    expect(engine.playCard(0, findCard(engine, "quick_step"), "").ok && deck.handSize() == 6 &&
               deck.discardPileSize() == 1,
           "quick step draws two before it enters discard");
    const int hp = firstEnemy(engine).hp();
    expect(engine.playCard(0, deck.handIndex(0, token), "enemy_0").ok && deck.handSize() == 5 &&
               firstEnemy(engine).hp() == hp - 6 && engine.events().front().handToken == token &&
               deck.handIndex(0, token) == -1,
           "draw does not change identities of held cards");
}

// 最后一击已结束战斗时，下一次点击不会扣能量、移动牌或触发遗物。
void testLethalActionRejectsFurtherInput() {
    sbire::BattleEngine engine;
    auto setup = makeSetup(sbire::CharacterId::LanternKeeper, "ash_wolf",
                           {"strike", "defend", "defend", "defend", "defend"}, {"poison_vial"});
    setup.enemies.clear();
    setup.enemies.push_back(sbire::createEnemy("ash_wolf", "enemy_0", -38, 0));
    engine.start(std::move(setup));
    expect(engine.playCard(0, findCard(engine, "strike"), "enemy_0").ok && engine.finished(),
           "lethal strike finishes before returning");
    const auto& state = engine.state();
    expect(!engine.playCard(0, findCard(engine, "defend"), "").ok && !engine.setEnded(0, true).ok &&
               state.deck().discardPileSize() == 1 && state.deck().handSize() == 4 &&
               state.energy() == 2 && state.player().block() == 0 &&
               firstEnemy(engine).status(sbire::StatusType::Poison) == 0,
           "no side effects from a late action");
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
        setup.deck.push_back(sbire::CardLibrary::create("strike"));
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
    expect(engine.playCard(0, firstStrike, "enemy_1").ok, "strike should hit enemy_1");
    expect(engine.state().enemy("enemy_1") != nullptr, "enemy_1 still exists");
    expect(engine.state().enemy("enemy_1")->alive() == false, "enemy_1 should be dead");
    expect(engine.state().phase() == sbire::BattlePhase::PlayerTurn,
           "battle continues while one enemy is alive");

    const int secondStrike = findCard(engine, "strike");
    expect(secondStrike >= 0, "second strike should be in hand");
    if (secondStrike < 0) {
        return;
    }
    expect(!engine.playCard(0, secondStrike, "missing").ok, "unknown target cannot redirect");
    expect(engine.playCard(0, secondStrike, "enemy_0").ok, "strike should hit enemy_0");
    expect(engine.state().allEnemiesDead(), "all enemies should be dead");
    expect(engine.state().phase() == sbire::BattlePhase::Victory,
           "victory only after all enemies die");
}

void testRedirectAfterDefeat() {
    sbire::BattleSetup setup;
    setup.character = sbire::CharacterId::LanternKeeper;
    setup.playerName = "测试角色";
    setup.playerMaxHp = 70;
    setup.playerHp = 70;
    setup.enemies.push_back(sbire::createEnemy("ash_wolf", "enemy_0", -40, 0));      // 4 HP
    setup.enemies.push_back(sbire::createEnemy("corrupt_vine", "enemy_1", -30, 0));  // 22 HP
    for (int i = 0; i < 5; ++i) {
        setup.deck.push_back(sbire::CardLibrary::create("strike"));
    }

    sbire::BattleEngine engine;
    engine.start(std::move(setup));

    // 两张斩击在同一段演出中锁定同一只敌人，第二步应报告实际转火目标。
    const int before = engine.state().enemy("enemy_1")->hp();
    expect(engine.playCard(0, 0, "enemy_0").ok && !engine.state().enemy("enemy_0")->alive(),
           "first strike kills original target");
    expect(engine.playCard(0, 0, "enemy_0").ok &&
               engine.events().front().targets == std::vector<std::string>{"enemy_1"} &&
               engine.state().enemy("enemy_1")->hp() == before - 6,
           "second strike reports and hits the surviving enemy");
}

void testCardsExposeDefaultAssetPaths() {
    const auto ids = sbire::CardLibrary::allCardIds();
    expect(!ids.empty() && !sbire::CardLibrary::contains("missing") &&
               !sbire::CardLibrary::create("missing") && !sbire::CardLibrary::info("missing"),
           "unknown card rejected by both lookups");
    for (const auto& id : ids) {
        const auto card = sbire::CardLibrary::create(id);
        expect(card != nullptr && card->id() == id && sbire::CardLibrary::contains(id) &&
                   card != sbire::CardLibrary::create(id),
               "one recipe, independent instances: " + id);
        if (!card) {
            continue;
        }
        const auto* info = sbire::CardLibrary::info(id);
        expect(info && info == sbire::CardLibrary::info(id) && info->id == id &&
                   info->name == card->name() && info->cost == card->cost() &&
                   info->target == card->target() && info->type == card->type() &&
                   info->description == card->description() && !info->description.empty() &&
                   info->imagePath == card->imagePath() && info->soundPath == card->soundPath() &&
                   card->effects().front() != sbire::CardLibrary::create(id)->effects().front(),
               "shared metadata, independent effects: " + id);
        expect(card->hasImage(), "card should have image path: " + id);
        expect(card->hasSound(), "card should have sound path: " + id);
        expect(card->imagePath() == "images/cards/" + id + ".png",
               "card imagePath should match convention: " + id);
        expect(card->soundPath() == "audio/cards/" + id + ".mp3",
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
        const auto result = engine.playCard(0, 0, "enemy_0");
        expect(result.ok, "spark should be playable");
    }

    // 3 张星火 = 9 伤害，第 3 张触发连击 +3，总计 12。
    expect(firstEnemy(engine).hp() == 32, "third card triggers 3 damage combo");
}

void testEnemyTemplateIds() {
    const std::vector<std::string> ids = {
        "ash_wolf",      "corrupt_vine", "ember_knight",   "cinder_hound",  "ash_moth",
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
    testImmediateActions();
    testDrawDuringContinuousPlay();
    testLethalActionRejectsFurtherInput();
    testMultipleEnemiesTargetAndVictory();
    testRedirectAfterDefeat();
    testCardsExposeDefaultAssetPaths();
    testEnemyTemplateIds();

    if (g_failures == 0) {
        std::cout << "All battle tests passed.\n";
        return 0;
    }
    std::cerr << g_failures << " test(s) failed.\n";
    return 1;
}
