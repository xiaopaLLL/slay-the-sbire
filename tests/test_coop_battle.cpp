// 用 04 的指定牌序做可复算的回归，测试不改变正式开局和敌人生成规则。
#include "coop_checks.h"

#include <algorithm>
#include <array>
#include <numeric>
#include <utility>

#include "core/BattleEngine.h"
#include "data/CardLibrary.h"
#include "data/EnemyLibrary.h"
#include "data/RelicLibrary.h"

namespace {
using namespace sbire;
using coop_test::check;

void fixedDeck(PlayerSetup& p, const std::array<std::string, 10>& draws, int needOnReshuffle) {
    // 反推开局洗牌前的位置。第 3 轮用实际的弃牌顺序重洗，找一个会抽到指定牌的种子。
    for (int seed = 1; seed <= 128; ++seed) {
        Rng rng(seed);
        std::array<int, 10> order, second;
        std::iota(order.begin(), order.end(), 0);
        std::iota(second.begin(), second.end(), 0);
        std::shuffle(order.begin(), order.end(), rng.engine());
        std::shuffle(second.begin(), second.end(), rng.engine());
        if (std::find(second.begin() + 5, second.end(), needOnReshuffle) == second.end())
            continue;
        p.seed = seed;
        p.deck.resize(draws.size());
        for (int i = 0; i < 10; ++i) p.deck[order[9 - i]] = CardLibrary::create(draws[i]);
        return;
    }
    throw std::runtime_error("third turn test setup");
}

void testThreeTurns() {
    BattleSetup s;
    s.teammate.emplace();
    s.teammate->character = CharacterId::AshDancer;
    s.teammate->playerHp = s.teammate->playerMaxHp = 62;
    s.relics.push_back(createRelic("ember_lamp"));
    s.teammate->relics.push_back(createRelic("cinder_bell"));
    fixedDeck(s,
              {"strike", "defend", "shield_bash", "strike", "defend", "strike", "strike",
               "ember_strike", "defend", "ember_veil"},
              0);
    fixedDeck(*s.teammate,
              {"spark", "feint", "feint", "flurry", "quick_step", "spark", "spark", "spark",
               "feint", "dance_step"},
              3);
    s.enemies.push_back(createEnemy("ash_wolf", "wolf", -8));
    BattleEngine game;
    game.start(std::move(s));
    const auto& state = game.state();
    const auto& a = state.participant(0);
    const auto& b = state.participant(1);
    const auto& wolf = *state.enemy("wolf");
    auto play = [&](int seat, const std::string& id, int hp) {
        const auto& hand = state.participant(seat).deck.hand();
        auto found =
            std::find_if(hand.begin(), hand.end(), [&](const auto& c) { return c->id() == id; });
        check(found != hand.end(), "missing " + id);
        const auto target = (*found)->target() == TargetType::Enemy ? "wolf" : "";
        check(game.playTeamCard(seat, static_cast<int>(found - hand.begin()), target).ok &&
                  wolf.hp() == hp,
              "wolf HP after " + id);
    };
    check(a.actor.block() == 5 && b.actor.status(StatusType::Strength) == 1 && wolf.hp() == 79,
          "setup");
    play(0, "strike", 73);
    play(1, "spark", 69);
    play(1, "feint", 69);
    check(game.setEnded(1, true).ok && b.deck.handSize() == 3, "preserve dancer's hand");
    play(0, "defend", 69);
    check(wolf.intent().damage == 9 && game.setEnded(1, false).ok, "respond to changed intent");
    play(1, "feint", 66);
    play(0, "shield_bash", 61);
    check(a.actor.block() == 14 && a.energy == 0 && game.setEnded(0, true).ok, "keeper ends");
    play(1, "flurry", 49);
    check(b.cardsPlayed == 4 && b.energy == 2 && game.setEnded(1, true).ok, "three hits, one play");
    check(state.turn() == 2 && a.actor.hp() == 70 && b.actor.hp() == 57 && a.actor.block() == 2 &&
              b.actor.block() == 0 && b.cardsPlayed == 0 && wolf.intent().damage == 7,
          "second turn");
    play(0, "ember_strike", 41);
    play(0, "strike", 35);
    play(0, "strike", 29);
    play(1, "spark", 25);
    play(1, "spark", 21);
    play(1, "spark", 14);
    play(1, "feint", 14);
    check(game.setEnded(1, true).ok && game.setEnded(0, true).ok, "joint end");
    check(state.turn() == 3 && wolf.intent().block == 12 && a.deck.handSize() == 5 &&
              b.deck.handSize() == 5,
          "reshuffle in round 3");
    play(1, "flurry", 2);
    play(0, "strike", 0);
    check(game.finished() && state.phase() == BattlePhase::Victory && a.actor.hp() == 65 &&
              b.actor.hp() == 52 && wolf.block() == 0 && state.turn() == 3,
          "documented team victory");
}

BattleSetup testSetup(std::string enemy, int hpBonus, std::string a, std::string b) {
    BattleSetup setup;
    setup.enemies.push_back(createEnemy(enemy, "enemy_0", hpBonus));
    setup.teammate.emplace();
    for (int i = 0; i < 5; ++i) {
        setup.deck.push_back(CardLibrary::create(a));
        setup.teammate->deck.push_back(CardLibrary::create(b));
    }
    return setup;
}

void testBattle() {
    auto setup = testSetup("ash_wolf", -8, "defend", "strike");
    setup.relics.push_back(createRelic("ember_lamp"));
    setup.teammate->relics.push_back(createRelic("ember_lamp"));
    BattleEngine engine;
    engine.start(std::move(setup));
    const auto& state = engine.state();
    auto& a = state.participant(0);
    auto& b = state.participant(1);
    auto& wolf = *state.enemies()[0];
    check(wolf.hp() == 79 && wolf.intent().damage == 7, "2.2x HP, not sum of shields");
    check(a.actor.block() == 5 && b.actor.block() == 5, "both lamps");
    check(!engine.playCard(0, {}).ok && !engine.endTurn().ok, "no implicit owner");
    check(engine.playTeamCard(0, 0, {}).ok && engine.playTeamCard(0, 0, {}).ok, "two blocks");
    check(wolf.intent().damage == 9 && engine.playTeamCard(1, 0, "enemy_0").ok, "live intent");
    check(engine.setEnded(0, true).ok && !engine.hasPendingWork(), "waiting not queued work");
    check(engine.setEnded(1, true).ok && state.turn() == 2 && wolf.hp() == 73, "joint turn");
    check(a.actor.hp() == 70 && b.actor.hp() == 66 && a.actor.block() == 3 && b.actor.block() == 0,
          "split blocking and next turn");
    check(wolf.intentIndex() == 1 && wolf.intent().damage == 7, "one enemy action");
    engine.setEnded(0, true);
    engine.setEnded(1, true);
    check(wolf.intent().block == 12, "double enemy shield");
    engine.playTeamCard(1, 0, "enemy_0");
    check(wolf.intent().block == 12, "no rescaling");
    engine.setEnded(0, true);
    engine.setEnded(1, true);
    check(wolf.block() == 12, "gain only once");

    auto poison = testSetup("ash_wolf", -8, "poison", "detonate");
    engine.start(std::move(poison));
    check(engine.playTeamCard(0, 1, "enemy_0").ok && engine.playTeamCard(1, 0, "enemy_0").ok,
          "combine poison");
    engine.setEnded(1, true);
    engine.setEnded(0, true);
    check(engine.state().enemy("enemy_0")->hp() == 65, "12 + 2 shared damage");
    engine.start(testSetup("ash_wolf", -8, "poison", "detonate"));
    engine.playTeamCard(1, 0, "enemy_0");
    engine.playTeamCard(0, 1, "enemy_0");
    engine.setEnded(1, true);
    engine.setEnded(0, true);
    check(engine.state().enemy("enemy_0")->hp() == 74, "reverse order deals only 5");

    auto two = testSetup("ash_moth", -33, "strike", "strike");
    two.enemies.push_back(createEnemy("ash_wolf", "enemy_1"));
    engine.start(std::move(two));
    check(engine.playTeamCard(1, 0, "enemy_0").ok && !engine.playTeamCard(0, 0, "enemy_0").ok &&
              engine.state().participant(0).energy == 3 &&
              engine.state().participant(0).deck.handSize() == 5,
          "dead target does not spend energy or retarget");
    check(engine.playTeamCard(0, 0, "enemy_1").ok, "can choose another target");
}

void testDown() {
    auto s = testSetup("ash_wolf", -8, "strike", "strike");
    s.playerHp = 1;
    BattleEngine game;
    game.start(std::move(s));
    game.setEnded(0, true);
    game.setEnded(1, true);
    check(!game.state().participant(0).actor.alive() && !game.finished(), "one survivor");
    check(!game.playTeamCard(0, 0, "enemy_0").ok && !game.setEnded(0, true).ok, "spectator");
    check(game.setEnded(1, true).ok && game.state().turn() == 3, "survivor can close turn");
    for (int turn = 0; turn < 40 && !game.finished(); ++turn) game.setEnded(1, true);
    check(game.state().phase() == BattlePhase::Defeat, "both down");
}

// 仅用开战回调布置「04」中有毒的队员，不向正式卡库或引擎加入测试开关。
struct StartWithPoison final : Relic {
    std::string name() const override {
        return "初始中毒";
    }
    std::string id() const override {
        return "test";
    }
    std::string description() const override {
        return {};
    }
    RelicTrigger trigger() const override {
        return RelicTrigger::BattleStart;
    }
    void onBattleStart(BattleState&, BattlePlayer& owner) override {
        owner.actor.addStatus(StatusType::Poison, 2);
    }
};

PlayerSetup& seatSetup(BattleSetup& s, int seat) {
    return seat == 0 ? static_cast<PlayerSetup&>(s) : *s.teammate;
}

void testOwners(int seat) {
    BattleEngine battle;
    const int other = 1 - seat;
    auto setup = testSetup("ash_wolf", -8, "flurry", "flurry");
    for (int i = 0; i < 2; ++i) {
        seatSetup(setup, i).character = CharacterId::AshDancer;
        seatSetup(setup, i).relics.push_back(createRelic("cinder_bell"));
    }
    seatSetup(setup, seat).relics.push_back(createRelic("cinder_bell"));
    battle.start(std::move(setup));
    check(battle.playTeamCard(seat, 0, "enemy_0").ok && battle.state().enemy("enemy_0")->hp() == 64,
          "extra strength belongs to the attacker");
    check(
        battle.playTeamCard(other, 0, "enemy_0").ok && battle.state().enemy("enemy_0")->hp() == 52,
        "other strength unchanged");
    auto relics = testSetup("ash_wolf", -8, "feint", "feint");
    for (int i = 0; i < 2; ++i) {
        auto& player = seatSetup(relics, i);
        for (int j = 0; j < 5; ++j) player.deck.push_back(CardLibrary::create("feint"));
        player.relics.push_back(createRelic(i == seat ? "clockwork_heart" : "poison_vial"));
    }
    battle.start(std::move(relics));
    const auto& enemy = *battle.state().enemy("enemy_0");
    battle.playTeamCard(seat, 0, "");
    check(enemy.status(StatusType::Poison) == 0, "other player's vial does not trigger");
    battle.playTeamCard(other, 0, "");
    check(enemy.status(StatusType::Poison) == 1, "owner's vial triggers");
    battle.setEnded(seat, true);
    battle.setEnded(other, true);
    check(enemy.hp() == 78 && enemy.status(StatusType::Poison) == 0 &&
              battle.state().participant(seat).deck.handSize() == 6 &&
              battle.state().participant(other).deck.handSize() == 5,
          "private relic draw and common poison");

    auto poison = testSetup("ash_wolf", -8, "defend", "defend");
    poison.relics.push_back(createRelic("ember_lamp"));
    poison.teammate->relics.push_back(createRelic("ember_lamp"));
    seatSetup(poison, seat).playerHp = 2;
    seatSetup(poison, seat).relics.push_back(std::make_unique<StartWithPoison>());
    battle.start(std::move(poison));
    battle.playTeamCard(seat, 0, "");
    battle.setEnded(seat, true);
    battle.setEnded(other, true);
    const auto& state = battle.state();
    check(!state.participant(seat).actor.alive() && state.participant(other).actor.hp() == 66 &&
              state.enemy("enemy_0")->intent().damage == 7,
          "poison bypasses block but intent stays locked");
}

void testConditions() {
    std::vector<std::unique_ptr<Enemy>> enemies;
    for (auto id : {"ash_wolf", "cinder_hound", "ash_moth", "slag_sentinel", "mirror_wraith"}) {
        enemies.push_back(createEnemy(id, id, 0, 1));
    }
    BattleState state(PlayerSetup{}, PlayerSetup{}, std::move(enemies));
    auto& a = state.participant(0).actor;
    auto& b = state.participant(1).actor;
    auto plan = [&](const char* id, int phase) {
        auto& e = *state.enemy(id);
        while (e.intentIndex() < phase) e.advanceIntent();
        e.planIntent(state);
        return e.intent();
    };
    a.setBlock(5);
    b.setBlock(5);
    check(plan("ash_wolf", 2).block == 12, "wolf base");
    b.setBlock(6);
    check(plan("ash_wolf", 2).damage == 9 && plan("ash_wolf", 2).block == 0, "wolf 6");
    a.setBlock(7);
    b.setBlock(8);
    check(plan("cinder_hound", 0).damage == 5 && plan("cinder_hound", 0).hits == 2, "hound 8");
    auto& hound = *state.enemy("cinder_hound");
    hound.takeDamage(hound.hp() / 2);
    check(plan("cinder_hound", 0).damage == 4, "half HP disables break");
    a.setStatus(StatusType::Poison, 3);
    b.setStatus(StatusType::Poison, 2);
    check(plan("ash_moth", 2).damage == 5, "moth uses max not sum");
    b.setStatus(StatusType::Poison, 4);
    check(plan("ash_moth", 2).block == 12, "moth 4");
    b.setBlock(9);
    check(plan("slag_sentinel", 1).damage == 9, "sentinel 9");
    b.setBlock(10);
    check(plan("slag_sentinel", 1).damage == 11 && plan("slag_sentinel", 2).block == 12,
          "sentinel 10");
    a.setBlock(4);
    check(plan("mirror_wraith", 0).totalDamage(1) == 11, "mirror with strength");
    b.takeDamage(100, true);
    check(plan("mirror_wraith", 2).totalDamage(1) == 7 && state.highestPoison() == 3,
          "ignore a downed player");
}

}  // namespace

void coop_test::testRules() {
    testBattle();
    testDown();
    testThreeTurns();
    testOwners(0);
    testOwners(1);
    testConditions();
}
