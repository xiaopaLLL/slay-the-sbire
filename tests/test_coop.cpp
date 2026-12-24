#include <array>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

#include "coop/CoopSession.h"
#include "coop_bot.h"
#include "coop_checks.h"
#include "data/CardLibrary.h"
#include "data/CharacterLibrary.h"
#include "data/RelicLibrary.h"
#include "net/CoopPeer.h"
#include "net/CoopProtocol.h"
#include "run/BattleBuilder.h"

namespace {
int cardActor(const sbire::play::BattleStep& v) {
    for (const auto& event : v.events) {
        if (event.kind == sbire::BattleEventKind::Card)
            return event.sourceId == "player_0" ? 0 : 1;
    }
    return -1;
}

using namespace sbire;
using namespace sbire::coop;

using coop_test::check;

struct Team {
    CoopSession game;
    int serial[2]{};
    explicit Team(int seed, int a = 1, int b = 1) : game("Lin", 42, seed) {
        check(game.join("Lin"), "guest joins with duplicate name");
        check(!game.join("extra"), "room full");
        send(0, {Op::Select, a});
        send(1, {Op::Select, b});
        send(0, {Op::Ready, 1});
        send(1, {Op::Ready, 1});
        send(1, {Op::Select, b});
        check(!game.view(0).other().ready, "role change clears ready");
        reject(0, {Op::Start});
        send(1, {Op::Ready, 1});
        reject(1, {Op::Start});
        send(0, {Op::Start});
        check(game.stage() == Stage::Map, "start on map");
    }

    Command make(int seat, Action action) {
        return game.view(seat).command(++serial[seat], action);
    }
    void send(int seat, Action action) {
        const auto result = game.submit(seat, make(seat, action));
        check(result.ok, "action failed " + result.reason);
    }
    void reject(int seat, Action action) {
        const int revision = game.revision();
        const auto result = game.submit(seat, make(seat, action));
        check(!result.ok && game.revision() == revision, "invalid action had a side effect");
    }
    void firstBattle() {
        auto v = game.view(0);
        auto choices = v.map.at(v.node).next;
        reject(0, {Op::Vote, v.node});
        send(0, {Op::Vote, choices.front()});
        reject(0, {Op::Vote, choices.back()});
        check(game.view(0).node == v.node, "first vote cannot move");
        send(1, {Op::Vote, choices.back()});
        check(game.stage() == Stage::Loading, "first node should be battle");
        v = game.view(0);
        check(v.node == choices.front() || v.node == choices.back(), "tie only between two votes");
        send(0, {Op::Loaded});
        reject(0, {Op::End});
        send(1, {Op::Loaded});
        check(game.stage() == Stage::Battle, "both loaded");
    }
};

void testProtocol() {
    using namespace sbire::net;
    Team team(1, 0, 1);
    Packet initial;
    initial.type = Message::Snapshot;
    initial.view = team.game.view(1);
    std::string frame = encode(initial);
    Packet received;
    auto badDeck = initial;
    badDeck.view.ownDeck.at(0) = "unknown";
    std::string stream = encode(badDeck);
    check(readPacket(stream, received) == ReadStatus::Invalid, "invalid deck entry");
    badDeck = initial;
    badDeck.view.ownDeck.pop_back();
    stream = encode(badDeck);
    check(readPacket(stream, received) == ReadStatus::Invalid, "incomplete deck");
    stream.clear();
    for (std::size_t i = 0; i < frame.size() - 1; ++i) {
        stream += frame[i];
        check(readPacket(stream, received) == ReadStatus::Incomplete, "partial frame");
    }
    stream += frame.back();
    team.firstBattle();
    initial.view = team.game.view(1);
    const auto battleFrame = encode(initial);
    check(battleFrame.find("\"ownDeck\"") == std::string::npos, "no repeated deck in battle");
    stream += battleFrame;
    check(readPacket(stream, received) == ReadStatus::Complete && received.view.map.size() > 0 &&
              received.view.ownDeck == characterDef(CharacterId::AshDancer).startingDeck &&
              received.view.map[0].next.size() > 0 && !stream.empty(),
          "map frame");
    check(readPacket(stream, received) == ReadStatus::Complete && stream.empty() &&
              received.view.hand.size() == 5 && received.view.enemies.size() > 0 &&
              received.view.hand[0].token == initial.view.hand[0].token,
          "battle frame");
    auto malformed = initial;
    malformed.view.hand[0].token = malformed.view.hand[1].token;
    stream = encode(malformed);
    check(readPacket(stream, received) == ReadStatus::Invalid, "duplicate hand token");
    malformed = initial;
    malformed.view.hand[0].token += 1;
    stream = encode(malformed);
    check(readPacket(stream, received) == ReadStatus::Invalid, "other player's hand in snapshot");
    malformed = initial;
    malformed.view.enemies.clear();
    stream = encode(malformed);
    check(readPacket(stream, received) == ReadStatus::Invalid, "missing encounter");
    stream = std::string(4, '\xff');
    check(readPacket(stream, received) == ReadStatus::Invalid, "oversized frame");
    stream = std::string(4, '\0');
    stream[3] = 2;
    stream += "{}";
    check(readPacket(stream, received) == ReadStatus::Invalid, "missing fields");
}

// 先明确战斗首包的起点，再检查新行、重复回执、跨场清空和日志缺口。
void testIncrementalLog() {
    using namespace sbire::net;
    Team team(1);
    team.firstBattle();
    auto& game = team.game;
    auto roundTrip = [](const Packet& packet) {
        auto bytes = encode(packet);
        Packet decoded;
        check(readPacket(bytes, decoded) == ReadStatus::Complete && bytes.empty(),
              "incremental snapshot round trip");
        return decoded;
    };
    View client;
    auto first = roundTrip(snapshot(client, game.view(1)));
    View initial;
    check(first.logFrom == 0 && !first.newLogLines.empty() && restoreLog(client, first, initial) &&
              initial.log == game.view(1).log,
          "initial battle log reconstructed");
    client = initial;
    for (int i = 0; i < 140 && game.stage() == Stage::Battle; ++i) {
        const int seat = i % 2;
        const auto prior = game.view(seat);
        if (!prior.canAct())
            continue;
        const auto action = coop_test::card(prior);
        team.send(seat, action);
        const auto current = game.view(1);
        auto delta = roundTrip(snapshot(client, current));
        check(delta.logFrom == static_cast<int>(client.log.size()) &&
                  delta.newLogLines.size() == current.log.size() - client.log.size() &&
                  delta.view.log.empty(),
              "wire carries only new lines");
        if (action.op == Op::Play) {
            const auto own = game.view(seat).events;
            check(!own.empty() && own.front().handToken == action.value &&
                      game.view(1 - seat).events.front().handToken == 0 &&
                      delta.view.events.front().handToken == (seat == 1 ? action.value : 0),
                  "only the card owner receives the draw token");
            auto invalid = delta;
            invalid.view.events.front().handToken = seat == 1 ? 0 : action.value;
            auto bytes = encode(invalid);
            Packet decoded;
            check(readPacket(bytes, decoded) == ReadStatus::Invalid, "misdirected event token");
        }
        View next;
        check(restoreLog(client, delta, next) && next.log == current.log,
              "log never loses its beginning");
        ++delta.logFrom;
        check(!restoreLog(client, delta, next), "gap rejected");
        client = std::move(next);
        const auto repeated = roundTrip(snapshot(client, current));
        check(repeated.newLogLines.empty() && repeated.view.events.empty(),
              "repeated acknowledgement carries no log or events");
    }
    check(client.finalBoard && client.finalBoard->turn > 0 && client.enemies.empty() &&
              !client.finalBoard->enemies.empty() && client.finalBoard->players[0].draw == 0 &&
              client.finalBoard->players[0].discard == 0 &&
              client.finalBoard->enemies.front().hp == 0,
          "the reward snapshot includes the actual final board without private pile counts");
    check(client.log.size() > 30 && client.stage == Stage::Reward,
          "full report retained beyond previous 30-line window");
    team.send(0, {Op::Choose, -1});
    team.send(1, {Op::Choose, -1});
    const auto map = roundTrip(snapshot(client, game.view(1)));
    View cleared;
    check(map.logFrom == 0 && map.newLogLines.empty() && restoreLog(client, map, cleared) &&
              cleared.log.empty(),
          "map clears finished battle history");
}

void testSession() {
    Team team(1);
    team.firstBattle();
    auto& game = team.game;
    auto a = game.view(0), b = game.view(1);
    check(a.me().handSize == 5 && a.hand.size() == 5 && b.hand.size() == 5, "two hands");
    check(a.me().strength == 1 && b.me().strength == 1 && a.me().hp == 62, "two starting bells");
    check(a.other().draw == 0 && b.other().draw == 0, "private piles");
    auto hand = a.hand[0];
    auto mark = a.command(1, {Op::Hover, hand.token});
    check(
        game.submit(0, mark).ok && game.view(1).preview == hand.id && game.view(0).preview.empty(),
        "show one card to other seat");
    check(game.submit(0, a.command(2, {Op::Hover, -1})).ok, "clear preview");
    check(!game.submit(0, mark).ok && game.view(1).preview.empty(), "stale hover");
    check(game.revision() == a.revision && game.view(1).log == b.log, "preview not a play");
    team.reject(1, {Op::Play, hand.token, 0});
    const int target = CardLibrary::create(hand.id)->target() == TargetType::Enemy ? 0 : -1;
    auto first = team.make(0, {Op::Play, hand.token, target});
    auto second = team.make(1, {Op::End});
    check(game.submit(0, first).ok, "first play");
    const auto after = game.view(1);
    check(after.other().played == 1 && after.me().played == 0 && after.me().handSize == 5,
          "correct owner");
    check(game.submit(0, first).ok && game.revision() == after.revision, "repeated success");
    first.action.op = Op::End;
    check(!game.submit(0, first).ok, "request number reuse");
    check(game.submit(1, second).ok, "same-turn action after state changed");
    team.reject(0, {Op::Play, hand.token, target});
    team.reject(1, {Op::Play, b.hand[1].token, 0});
    check(game.view(1).me().handSize == 5 && game.view(1).me().ended, "end preserves hand");
    team.send(1, {Op::Resume});
    team.send(1, {Op::End});
    auto resume = team.make(1, {Op::Resume});
    team.send(0, {Op::End});
    check(!game.submit(1, resume).ok && game.view(0).turn == 2, "late resume");
    team.reject(1, {Op::Play, b.hand[0].token, -1});
}

void testFirstReward() {
    Team team(1);
    team.firstBattle();
    auto& game = team.game;
    const auto prior = game.view(0);
    auto stalePlay = prior.command(501, coop_test::card(prior));
    for (int step = 0; step < 300 && game.stage() == Stage::Battle; ++step) {
        const int seat = step % 2;
        const auto v = game.view(seat);
        if (v.canAct())
            team.send(seat, coop_test::card(v));
    }
    auto a = game.view(0);
    auto b = game.view(1);
    check(a.stage == Stage::Reward && a.choices.size() == 3 && b.choices.size() == 3 &&
              a.me().deckSize == 10 && b.me().deckSize == 10 && a.me().wins == 1 &&
              b.me().wins == 1,
          "independent reward after one win");
    check(!game.submit(0, stalePlay).ok && game.revision() == a.revision, "old encounter");
    team.reject(0, {Op::Choose, 3});
    auto request = team.make(0, {Op::Choose, 0});
    check(game.submit(0, request).ok, "first reward choice");
    auto waiting = game.view(1);
    check(waiting.other().ready && !waiting.me().ready && waiting.choices == b.choices &&
              waiting.other().deckSize == 10 && waiting.selection == -1,
          "wait for both before adding cards");
    team.reject(0, {Op::Choose, -1});
    team.send(1, {Op::Choose, -1});
    auto map = game.view(0);
    check(map.stage == Stage::Map && map.me().deckSize == 11 && map.other().deckSize == 10 &&
              map.choices.empty(),
          "11 / 10 on map");
    check(map.ownDeck.size() == 11 && map.ownDeck.back() == a.choices.front() &&
              game.view(1).ownDeck == prior.ownDeck,
          "reward changes only its owner's deck");
    request.number += 400;
    check(!game.submit(0, request).ok && game.revision() == map.revision, "no reward re-entry");
    for (int seat : {0, 1}) team.send(seat, {Op::Vote, coop_test::vote(map)});
    for (int seat : {0, 1}) team.send(seat, {Op::Loaded});
    a = game.view(0);
    b = game.view(1);
    check(a.stage == Stage::Battle && a.me().draw == 6 && b.me().draw == 5 &&
              a.me().hp == map.me().hp && b.me().hp == map.other().hp,
          "next battle keeps personal progress");
    check(!game.submit(0, stalePlay).ok, "reject first battle token in round 1 of second battle");
}

// 在每个房间边界复算写回结果。从模拟客户端可见字段检查，不直接拿房主进度。
void checkRoom(const View& before, const View& after, const View& otherBefore, Action action,
               NodeType nodeType) {
    check(after.step > before.step && after.revision == before.revision + 1, "single transition");
    if (before.stage == Stage::Battle) {
        if (after.stage == Stage::Defeat) {
            check(!after.me().hp && !after.other().hp, "defeat requires both down");
            return;
        }
        const bool final = nodeType == NodeType::Boss;
        check(after.stage == (final ? Stage::Victory : Stage::Reward), "only boss wins the run");
        for (int seat : {0, 1}) {
            const auto& earlier = before.players[seat];
            const auto& later = after.players[seat];
            check(later.wins == earlier.wins + 1 && later.deckSize == earlier.deckSize,
                  "settle once");
            if (!final)
                check(later.hp > 0, "rescue before reward");
            if (earlier.hp == 0)
                check(later.hp == (final ? 0 : 1), "downed survivor or final 0");
        }
        return;
    }
    if (before.stage != Stage::Reward && before.stage != Stage::Rest &&
        before.stage != Stage::Treasure)
        return;
    check(after.stage == Stage::Map && after.node == before.node && after.route == before.route &&
              !after.me().ready && !after.other().ready,
          "finish same room together");
    std::array<int, 2> picks{};
    picks[before.self] = action.value;
    picks[otherBefore.self] = otherBefore.selection;
    int awards = 0;
    for (int seat : {0, 1}) {
        const auto& prior = before.players[seat];
        const auto& now = after.players[seat];
        const auto added =
            static_cast<int>(now.relics.size()) - static_cast<int>(prior.relics.size());
        check(added == 0 || added == 1, "at most one relic for each player");
        int hp = prior.hp;
        if (added == 1) {
            ++awards;
            const auto& item = now.relics.back();
            check(std::find(prior.relics.begin(), prior.relics.end(), item) == prior.relics.end(),
                  "no duplicate relic");
            const int bonus = relicMaxHpBonus(item);
            check(now.maxHp == prior.maxHp + bonus, "relic maximum HP");
            hp += bonus;
        }
        if (before.stage == Stage::Reward) {
            const bool eligible =
                nodeType == NodeType::Elite && prior.relics.size() < allRelicIds().size();
            check(added == int(eligible) && now.deckSize == prior.deckSize + int(picks[seat] >= 0),
                  "personal card and elite relic");
        } else if (before.stage == Stage::Rest) {
            check(prior.healAmount == std::min(prior.maxHp - prior.hp, prior.maxHp * 3 / 10),
                  "camp shows actual recovery per target");
            for (int pick : picks) {
                if (pick == seat)
                    hp = std::min(prior.maxHp, hp + prior.healAmount);
            }
            check(!added, "rest gives no relic");
        }
        check(now.hp == hp, "camp or relic HP applied exactly once");
    }
    if (before.stage == Stage::Treasure) {
        check(awards == static_cast<int>(before.choices.size()), "award all treasure exactly once");
        for (auto& item : before.choices) {
            int owners = 0;
            for (auto& p : after.players) {
                owners += static_cast<int>(std::count(p.relics.begin(), p.relics.end(), item));
            }
            check(owners == 1, "one owner per chest relic");
        }
    }
}

View runChapter(int seed, int a, int b, bool trace = false) {
    Team team(seed, a, b);
    NodeType nodeType = NodeType::Start;
    for (int step = 0; step < 4000; ++step) {
        bool moved = false;
        for (int i = 0; i < 2; ++i) {
            const auto v = team.game.view(i);
            if (terminal(v.stage)) {
                check(v.stage == team.game.view(1 - i).stage, "same final status");
                if (v.stage == Stage::Victory)
                    check(v.route.size() == 17, "full chapter");
                return v;
            }
            const auto action = coop_test::next(v, i ? b : a);
            if (!action)
                continue;
            if (trace && v.stage == Stage::Map && !v.other().ready) {
                std::cout << "node " << v.node << " hp " << v.players[0].hp << "/"
                          << v.players[1].hp << " cards " << v.players[0].deckSize << "/"
                          << v.players[1].deckSize << " " << v.notice << "\n";
            }
            const auto other = team.game.view(1 - i);
            team.send(i, *action);
            const auto after = team.game.view(i);
            if (v.step != after.step) {
                if (v.stage == Stage::Map)
                    nodeType = v.map.at(after.node).type;
                checkRoom(v, after, other, *action, nodeType);
            }
            moved = true;
        }
        check(moved, "stalled chapter");
    }
    throw std::runtime_error("too many turns");
}

void testNetwork() {
    using namespace sbire::net;
    using namespace std::chrono;
    CoopPeer host, guest, extra;
    check(host.host("甲", 0, 1), "listen");
    check(!extra.join("乙", "bad address", host.port()), "invalid IPv4");
    check(guest.join("甲", "127.0.0.1", host.port()), "join via localhost");
    check(guest.port() == host.port(), "display the same port on both devices");
    std::vector<int> hostEvents, guestEvents;
    auto pump = [&](auto condition, const std::string& message) {
        const auto until = steady_clock::now() + seconds(3);
        do {
            for (const auto& frame : host.poll().steps) hostEvents.push_back(cardActor(frame));
            for (const auto& frame : guest.poll().steps) guestEvents.push_back(cardActor(frame));
            extra.poll();
            if (condition())
                return;
            std::this_thread::sleep_for(milliseconds(1));
        } while (steady_clock::now() < until);
        throw std::runtime_error(message + " / " + host.message() + " / " + guest.message());
    };
    pump([&] { return guest.link() == Link::Active; }, "join handshake");
    check(extra.join("旁人", "127.0.0.1", host.port()), "extra connection");
    pump([&] { return extra.link() == Link::Closed; }, "reject full room");
    check(guest.link() == Link::Active && host.submit({Op::Select, 1}), "keep original peer");
    check(host.submit({Op::Ready, 1}), "host ready");
    guest.leave();
    pump([&] { return host.view().other().name.empty(); }, "free guest seat");
    check(!host.view().me().ready, "replace player clears ready");
    check(guest.join("乙", "127.0.0.1", host.port()), "new lobby participant");
    pump([&] { return guest.link() == Link::Active; }, "new guest");
    auto sync = [&] {
        pump([&] { return guest.view().revision == host.view().revision && !guest.pending(); },
             "sync snapshots");
        // 两台机器只比较公开战况，私人手牌、牌组和抽弃信息不参与比较。
        const auto& a = host.view();
        const auto& b = guest.view();
        check(a.stage == b.stage && a.node == b.node && a.turn == b.turn && a.log == b.log &&
                  a.enemies.size() == b.enemies.size(),
              "same stage, encounter and public log");
        for (int i = 0; i < kSeats; ++i) {
            const auto& x = a.players[i];
            const auto& y = b.players[i];
            check(x.name == y.name && x.role == y.role && x.hp == y.hp && x.block == y.block &&
                      x.energy == y.energy && x.ended == y.ended && x.handSize == y.handSize,
                  "synchronized public seat state");
        }
        for (std::size_t i = 0; i < a.enemies.size(); ++i)
            check(a.enemies[i].instanceId == b.enemies[i].instanceId &&
                      a.enemies[i].hp == b.enemies[i].hp &&
                      a.enemies[i].intent == b.enemies[i].intent,
                  "synchronized enemies after each action");
    };
    check(host.submit({Op::Ready, 1}) && guest.submit({Op::Select, 1}), "ready and select");
    sync();
    guest.submit({Op::Ready, 1});
    sync();
    host.submit({Op::Start});
    sync();
    check(guest.view().stage == Stage::Map, "map on client");
    const auto guestDeck = guest.view().ownDeck;
    check(guestDeck.size() == 10, "guest map has the full run deck");
    const int node = coop_test::vote(guest.view());
    play::IGamePort& remote = guest;
    play::IGamePort& local = host;
    check(remote.submit(GameAction{ChooseNode{node}}) == play::Receipt::Sent && guest.pending(),
          "guest waits for host receipt");
    check(local.submit(GameAction{ChooseNode{node}}) == play::Receipt::Accepted,
          "host accepts a local vote");
    sync();
    check(guest.view().stage == Stage::Loading, "same encounter");
    local.submit(play::Loaded{});
    remote.submit(play::Loaded{});
    sync();
    check(guest.view().stage == Stage::Battle && guest.view().ownDeck == guestDeck,
          "open shared turn with deck from loading");
    const int revision = guest.view().revision;
    host.submit({Op::Hover, host.view().hand.at(0).token});
    guest.submit({Op::Hover, guest.view().hand.at(0).token});
    pump([&] { return !host.view().preview.empty() && !guest.view().preview.empty(); }, "hover");
    check(guest.view().preview == host.view().hand.at(0).id &&
              host.view().preview == guest.view().hand.at(0).id,
          "bidirectional hover");
    host.submit({Op::Hover, -1});
    guest.submit({Op::Hover, -1});
    pump([&] { return host.view().preview.empty() && guest.view().preview.empty(); }, "clear");
    check(host.view().revision == revision && !guest.pending(), "no preview revision");
    guest.submit({Op::Play, host.view().hand.at(0).token, 0});
    check(guest.pending() && !guest.submit({Op::End}), "one pending only");
    sync();
    check(!guest.message().empty() && guest.view().revision == revision,
          "rejected action released");
    check(guest.submit(coop_test::card(guest.view())) && host.submit(coop_test::card(host.view())),
          "concurrent plays");
    sync();
    check(guest.view().me().played == 1 && guest.view().other().played == 1 &&
              guest.view().log == host.view().log,
          "shared log and independent counts");
    check(hostEvents == guestEvents && hostEvents.size() == 2 && hostEvents[0] != hostEvents[1],
          "two events in one frame, no extra hover or rejection events");
    local.submit(GameAction{EndTurn{}});
    remote.submit(GameAction{EndTurn{}});
    sync();
    check(guest.view().ownDeck == guestDeck, "draw and discard do not change the run deck");
    check(hostEvents == guestEvents && hostEvents.size() == 4 && hostEvents[2] == -1 &&
              hostEvents.back() == -1,
          "one waiting step followed by the common enemy turn");
    guest.leave();
    pump([&] { return host.link() == Link::Closed; }, "mid-battle departure");
    check(host.view().route.empty() && !host.hosting(), "no retained progress");
}

// 使用与界面相同的主线程轮询。断开后再轮询一端，避免只检查断开前的画面。
void testNetworkExit(Stage stopAt) {
    using namespace sbire::net;
    using namespace std::chrono;
    CoopPeer host, guest;
    int hostFinal = 0, guestFinal = 0;
    check(host.host("房主", 0, 1), "start chapter");
    const int port = host.port();
    check(guest.join("成员", "127.0.0.1", port), "join chapter");
    auto drive = [&](CoopPeer& peer, int role) {
        const auto& v = peer.view();
        if (peer.link() != Link::Active || peer.pending())
            return;
        if (stopAt == Stage::Reward && v.stage == Stage::Reward)
            return;
        if (stopAt == Stage::Defeat && v.stage == Stage::Battle) {
            if (v.canAct())
                peer.submit({Op::End});
            return;
        }
        const auto a = coop_test::next(v, role);
        if (a)
            peer.submit(*a);
    };
    const auto deadline = steady_clock::now() + seconds(12);
    for (int loop = 0;; ++loop) {
        for (const auto& frame : host.poll().steps)
            if (terminal(frame.stage))
                ++hostFinal;
        for (const auto& frame : guest.poll().steps)
            if (terminal(frame.stage))
                ++guestFinal;
        check(steady_clock::now() < deadline && host.link() != Link::Closed &&
                  guest.link() != Link::Closed,
              "unexpected interruption during chapter: " + host.message() + guest.message());
        if (host.view().stage == stopAt && guest.view().stage == stopAt && !guest.pending())
            break;
        check(host.link() != Link::Finished || host.view().stage == stopAt, "unexpected result");
        drive(host, 0);
        drive(guest, 1);
        if (loop % 10 == 0)
            std::this_thread::sleep_for(milliseconds(1));
    }
    const auto before = host.view();
    check(before.revision == guest.view().revision && before.route == guest.view().route &&
              before.log == guest.view().log,
          "same ending on both screens");
    if (stopAt == Stage::Reward) {
        host.submit({Op::Choose, 0});
        guest.leave();
        for (int i = 0; i < 100 && host.link() != Link::Closed; ++i) {
            host.poll();
            std::this_thread::sleep_for(milliseconds(1));
        }
        check(host.link() == Link::Closed && host.view().route.empty(),
              "lost partner during reward");
    } else {
        check(host.link() == Link::Finished && guest.link() == Link::Finished, "both see outcome");
        check(hostFinal == 1 && guestFinal == 1 && !before.events.empty() &&
                  before.events.size() == guest.view().events.size(),
              "terminal battle events delivered exactly once to both peers");
        if (stopAt == Stage::Defeat) {
            check(before.events.front().kind == BattleEventKind::Enemy &&
                      before.events.back().kind == BattleEventKind::Fallen,
                  "the final enemy action precedes defeat");
        }
        auto& first = stopAt == Stage::Victory ? host : guest;
        auto& last = stopAt == Stage::Victory ? guest : host;
        first.leave();
        for (int i = 0; i < 10; ++i) {
            last.poll();
            std::this_thread::sleep_for(milliseconds(1));
        }
        check(last.link() == Link::Finished && last.view().stage == stopAt &&
                  last.view().revision == before.revision && last.view().log == before.log &&
                  !last.submit({Op::End}),
              "peer return to menu preserves terminal result");
        last.leave();
    }
    check(host.host("新局", port, 1) && host.view().stage == Stage::Lobby &&
              host.view().route.empty() && host.view().me().role == -1 &&
              !host.view().other().ready,
          "fresh room on same port");
}

void testVersions() {
    using namespace sbire::net;
    using namespace std::chrono;
    CoopPeer host;
    check(host.host("房主", 0, 1), "host for compatibility test");
    for (int i = 0; i < 3; ++i) {
        LanTransport client;
        std::string error;
        check(client.join("127.0.0.1", host.port(), error), "client handshake");
        bool sent = false, rejected = false;
        for (int j = 0; j < 1000 && !rejected; ++j) {
            std::vector<Packet> packets;
            host.poll();
            client.poll(packets, error);
            if (!sent && client.connected()) {
                Packet p;
                p.type = Message::Join;
                p.text = "乙";
                if (i == 0)
                    ++p.protocol;
                if (i == 1)
                    ++p.rules;
                if (i == 2)
                    ++p.content;
                sent = client.send(p);
            }
            for (const auto& p : packets) {
                if (p.type == Message::Reject && !p.text.empty())
                    rejected = true;
            }
            std::this_thread::sleep_for(milliseconds(1));
        }
        check(rejected && host.link() == Link::Active && host.view().other().name.empty(),
              "bad version does not occupy seat");
    }
}

// 可选的实时检测，默认测试不要求等待数十秒。
void testIdleConnection() {
    using namespace sbire::net;
    using namespace std::chrono;
    CoopPeer host, guest;
    check(host.host("甲", 0, 1) && guest.join("乙", "127.0.0.1", host.port()), "connect");
    auto deadline = steady_clock::now() + seconds(27);
    while (steady_clock::now() < deadline) {
        host.poll();
        guest.poll();
        std::this_thread::sleep_for(milliseconds(20));
    }
    check(host.link() == Link::Active && guest.link() == Link::Active &&
              host.view().other().name == "乙",
          "idle but both heartbeats are alive");
    std::cout << "27s idle, both seats connected" << std::endl;
    // 模拟乙停止处理消息，套接字保持打开。大厅须回收乙的席位。
    deadline = steady_clock::now() + seconds(28);
    while (!host.view().other().name.empty() && steady_clock::now() < deadline) {
        host.poll();
        std::this_thread::sleep_for(milliseconds(25));
    }
    check(
        host.link() == Link::Active && host.view().other().name.empty() && !host.message().empty(),
        "heartbeat timeout releases lobby seat");
    std::cout << "Unresponsive guest timed out" << std::endl;
}

int runPeer(int argc, char** argv) {
    using namespace sbire::net;
    using namespace std::chrono;
    const bool host = std::string(argv[1]) == "--host";
    check(argc >= 5, "--host PORT ROLE SEED or --guest PORT ROLE ADDRESS");
    const int port = std::stoi(argv[2]);
    const int role = std::stoi(argv[3]);
    CoopPeer peer;
    if (host) {
        check(peer.host("房主", port, std::stoul(argv[4])), "listen failed");
        std::cout << "READY " << peer.port() << std::endl;
    } else {
        check(peer.join("队友", argv[4], port), "join failed");
    }
    const auto until = steady_clock::now() + seconds(90);
    int previous = -1;
    int plays = 0;
    while (steady_clock::now() < until) {
        for (const auto& frame : peer.poll().steps) {
            if (cardActor(frame) == peer.view().self)
                ++plays;
        }
        const auto& v = peer.view();
        if (peer.link() == Link::Closed)
            throw std::runtime_error(peer.message());
        if (peer.link() == Link::Finished) {
            std::cout << "PLAYED " << plays << "\nRESULT "
                      << (v.stage == Stage::Victory ? "VICTORY" : "DEFEAT")
                      << " revision=" << v.revision << " hp=" << v.players[0].hp << "/"
                      << v.players[1].hp << " cards=" << v.players[0].deckSize << "/"
                      << v.players[1].deckSize << " relics=" << v.players[0].relics.size() << "/"
                      << v.players[1].relics.size() << " wins=" << v.players[0].wins << "/"
                      << v.players[1].wins << " path=";
            for (int id : v.route) std::cout << id << ",";
            std::cout << std::endl;
            check(plays > 0, "did not play");
            return 0;
        }
        if (peer.link() == Link::Active && !peer.pending()) {
            if (previous != v.step) {
                std::cout << "step=" << v.step << " stage=" << static_cast<int>(v.stage)
                          << " node=" << v.node << " " << v.notice << std::endl;
                previous = v.step;
            }
            if (auto action = coop_test::next(v, role)) {
                peer.submit(*action);
            }
        }
        std::this_thread::sleep_for(milliseconds(2));
    }
    throw std::runtime_error("network test timeout");
}

}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc > 1 && (std::string(argv[1]) == "--host" || std::string(argv[1]) == "--guest"))
            return runPeer(argc, argv);
        if (argc > 1 && std::string(argv[1]) == "--idle") {
            testIdleConnection();
            return 0;
        }
        testProtocol();
        testIncrementalLog();
        testNetwork();
        testVersions();
        testNetworkExit(Stage::Reward);
        testNetworkExit(Stage::Defeat);
        testNetworkExit(Stage::Victory);
        testSession();
        testFirstReward();
        coop_test::testRules();
        const int runs = argc > 1 ? std::stoi(argv[1]) : 4;
        for (int combo = 0; combo < 4; ++combo) {
            int won = 0;
            int boss = 0;
            for (int seed = 1; seed <= runs; ++seed) {
                const auto v = runChapter(seed, combo / 2, combo % 2, argc > 2 && seed == 1);
                if (v.route.size() == 17)
                    ++boss;
                if (v.stage == Stage::Victory) {
                    if (!won)
                        std::cout << "First win seed " << seed << " ";
                    ++won;
                }
            }
            if (runs >= 4)
                check(won > 0, "each role pair can clear a chapter");
            std::cout << "Roles " << combo / 2 << "/" << combo % 2 << " reached boss " << boss
                      << ", won " << won << "/" << runs << "\n";
        }
        std::cout << "All co-op tests passed.\n";
    } catch (const std::exception& e) {
        std::cerr << "[FAIL] " << e.what() << "\n";
        return 1;
    }
    return 0;
}
