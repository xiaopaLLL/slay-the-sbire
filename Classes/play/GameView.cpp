#include "play/GameView.h"

#include <stdexcept>

#include "core/BattleEngine.h"
#include "run/GameSession.h"

namespace sbire::play {
namespace {

std::string describeIntent(const Enemy& enemy, bool team) {
    if (!enemy.alive())
        return "已击倒";
    const auto& intent = enemy.intent();
    const int strength = enemy.status(StatusType::Strength);
    if (!team)
        return intent.describe(strength);
    if (intent.kind == IntentKind::Attack) {
        const auto hits = intent.hits > 1 ? " × " + std::to_string(intent.hits) : std::string{};
        return "每人 " + std::to_string(intent.damage + strength) + hits;
    }
    if (intent.kind == IntentKind::AttackDefend) {
        return "每人 " + std::to_string(intent.damage + strength) + " / 自盾 " +
               std::to_string(intent.block);
    }
    if (intent.kind == IntentKind::Debuff)
        return "每人中毒 " + std::to_string(intent.poison);
    return intent.describe(strength);
}

}  // namespace

Stage stageOf(RunPhase phase) {
    switch (phase) {
        case RunPhase::Map:
            return Stage::Map;
        case RunPhase::Battle:
            return Stage::Battle;
        case RunPhase::Reward:
            return Stage::Reward;
        case RunPhase::RelicReward:
            return Stage::RelicReward;
        case RunPhase::Rest:
            return Stage::Rest;
        case RunPhase::Treasure:
            return Stage::Treasure;
        case RunPhase::Victory:
            return Stage::Victory;
        case RunPhase::Defeat:
            return Stage::Defeat;
    }
    throw std::logic_error("未知的整局阶段");
}

GameView makeView(const GameSession& session, int seat) {
    if (seat < 0 || seat >= session.playerCount())
        throw std::out_of_range("席位无效");
    GameView v;
    v.playerCount = session.playerCount();
    v.self = seat;
    v.stage = stageOf(session.phase());
    v.node = session.map().currentNode();
    v.route = session.map().route();
    v.selection = session.selection(seat).value_or(-1);
    v.notice = session.notice();
    if (v.stage == Stage::Map || v.stage == Stage::Battle)
        v.ownDeck = session.run(seat).deck();
    v.events = session.events();
    // 最后一击已离开战斗房间，仍用只读战场核对本人的实例 ID。
    if (!v.events.empty()) {
        const auto& selfId = session.battle().state().participant(seat).actor.id();
        for (auto& event : v.events)
            if (event.sourceId != selfId)
                event.handToken = 0;
    }
    if (v.stage == Stage::Map) {
        v.map = session.map().nodes();
        v.available = session.map().available();
        v.columns = session.map().columns();
    } else {
        v.encounter = session.encounter().name;
        v.boss = session.encounter().boss;
    }
    if (v.stage == Stage::Reward)
        v.choices = session.cardRewards(seat);
    if (v.stage == Stage::Treasure || v.stage == Stage::RelicReward)
        v.choices = session.relicRewards();
    const bool fighting = v.stage == Stage::Battle;
    for (int i = 0; i < v.playerCount; ++i) {
        auto& p = v.players[i];
        const auto& run = session.run(i);
        p.role = static_cast<int>(run.character());
        p.ready = session.selection(i).has_value();
        p.healAmount = session.restHealAmount(i);
        p.hp = run.hp();
        p.maxHp = run.maxHp();
        p.cardsAdded = run.cardsAdded();
        p.deckSize = static_cast<int>(run.deck().size());
        p.relics = run.relics();
        p.wins = run.battlesWon();
    }
    if (!session.hasBattle() || v.stage == Stage::Map)
        return v;

    const auto& state = session.battle().state();
    v.log = state.log();
    if (!fighting && v.events.empty())
        return v;

    // 战斗中的增量和最后一击取自同一份真实战场。战后救援与领奖不会改写最后一帧。
    BoardView& board = fighting ? static_cast<BoardView&>(v) : v.finalBoard.emplace();
    if (!fighting)
        board.players = v.players;
    board.turn = state.turn();
    for (int i = 0; i < v.playerCount; ++i) {
        auto& p = board.players[i];
        const auto& player = state.participant(i);
        p.instanceId = player.actor.id();
        p.hp = player.actor.hp();
        p.block = player.actor.block();
        p.strength = player.actor.status(StatusType::Strength);
        p.poison = player.actor.status(StatusType::Poison);
        p.energy = player.energy;
        p.played = player.cardsPlayed;
        p.ended = player.ended;
        const auto& deck = player.deck;
        p.handSize = deck.handSize();
        if (i != seat)
            continue;
        p.draw = deck.drawPileSize();
        p.discard = deck.discardPileSize();
        if (fighting) {
            for (int j = 0; j < p.handSize; ++j) {
                const auto& card = deck.hand()[j];
                v.hand.push_back(
                    {card->id(), deck.tokenAt(seat, j), v.canAct() && card->affordable(p.energy)});
            }
        }
    }
    for (const auto& enemy : state.enemies()) {
        const auto& intent = enemy->intent();
        const bool attacks =
            intent.kind == IntentKind::Attack || intent.kind == IntentKind::AttackDefend;
        const int incoming =
            attacks && enemy->alive() ? intent.totalDamage(enemy->status(StatusType::Strength)) : 0;
        board.enemies.push_back({enemy->id(), enemy->templateId(), enemy->name(),
                                 describeIntent(*enemy, v.playerCount > 1), intent.kind, incoming,
                                 enemy->hp(), enemy->maxHp(), enemy->block(),
                                 enemy->status(StatusType::Poison),
                                 enemy->status(StatusType::Strength)});
    }
    return v;
}

}  // namespace sbire::play
