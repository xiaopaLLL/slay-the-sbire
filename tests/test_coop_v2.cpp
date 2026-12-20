#include <chrono>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

#include "core/BattleEngine.h"
#include "core/BattleState.h"
#include "core/Card.h"
#include "coop/CoopSession.h"
#include "net/CoopPeer.h"
#include "net/CoopProtocol.h"

using namespace sbire;

namespace {

void check(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void pump(net::CoopPeer& host, net::CoopPeer& guest, int milliseconds = 3000) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
    while (std::chrono::steady_clock::now() < deadline) {
        host.update();
        guest.update();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        if (host.link() == net::Link::Active && guest.link() == net::Link::Active) {
            return;
        }
    }
}

void waitFor(net::CoopPeer& host, net::CoopPeer& guest, const std::function<bool()>& condition,
             int milliseconds = 3000) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
    while (std::chrono::steady_clock::now() < deadline) {
        host.update();
        guest.update();
        if (condition()) {
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    throw std::runtime_error("timeout waiting for co-op state");
}

void testProtocol() {
    net::Packet packet;
    packet.type = net::Message::Action;
    packet.seat = 1;
    packet.seq = 7;
    packet.actionKind = static_cast<int>(coop::ActionKind::PlayCard);
    packet.handToken = 12;
    packet.targetId = "enemy_0";
    packet.names[0] = "甲";
    packet.names[1] = "乙";
    packet.roles[0] = 0;
    packet.roles[1] = 1;
    packet.readies[0] = true;

    const auto frame = net::encode(packet);
    std::string buffer = frame;
    net::Packet decoded;
    check(net::readPacket(buffer, decoded) == net::ReadStatus::Complete, "protocol roundtrip");
    check(buffer.empty(), "protocol consumes frame");
    check(decoded.type == net::Message::Action && decoded.seq == 7 && decoded.seat == 1,
          "protocol fields");
    check(decoded.names[0] == "甲" && decoded.names[1] == "乙" && decoded.roles[1] == 1,
          "protocol arrays");
}

void testSession() {
    coop::CoopSession host(0, true, "甲");
    coop::CoopSession guest(1, false, "乙");
    check(host.setRole(0) && guest.setRole(1), "set roles");
    host.setPlayer(1, "乙", 1, true);
    check(host.lobby().players[1].ready, "host lobby");
    check(host.setReady(true) && host.canStart(), "host can start");

    const auto config = host.makeStartConfig(42);
    check(host.start(config), "host start");
    check(guest.start(config), "guest start");
    check(host.started() && guest.started(), "both started");
    check(host.stateHash() == guest.stateHash(), "same initial hash");

    const auto& hand = host.battle()->state().participant(0).deck.hand();
    check(!hand.empty(), "host has hand");
    coop::Action action;
    action.kind = coop::ActionKind::PlayCard;
    action.seat = 0;
    action.handToken = host.battle()->state().participant(0).deck.entryAt(0);
    action.targetId = hand[0]->target() == TargetType::Enemy ? "enemy_0" : "";
    CommandResult hostResult;
    check(host.submitAction(action, hostResult), "host action accepted");
    CommandResult guestResult;
    check(guest.submitAction(action, guestResult), "guest action accepted");
    check(host.stateHash() == guest.stateHash(), "same hash after action");
}

void testNetwork() {
    net::CoopPeer host;
    net::CoopPeer guest;
    check(host.host("甲", 0), "host listen");
    check(guest.join("乙", "127.0.0.1", host.port()), "guest join");
    pump(host, guest);

    check(host.setRole(0) && guest.setRole(1), "network roles");
    check(host.setReady(true) && guest.setReady(true), "network ready");
    waitFor(host, guest, [&]() { return host.canStart() && guest.session().lobby().players[0].ready; });
    check(host.start(), "network start");
    waitFor(host, guest, [&]() { return host.inBattle() && guest.inBattle(); });
    check(host.session().stateHash() == guest.session().stateHash(), "network initial hash");

    coop::Action bad;
    bad.kind = coop::ActionKind::PlayCard;
    bad.handToken = 999999;
    check(guest.submitAction(bad), "bad request sent");
    waitFor(host, guest, [&]() { return !guest.pending(); });
    check(host.link() == net::Link::Active && guest.link() == net::Link::Active,
          "reject keeps connection");
    check(host.session().stateHash() == guest.session().stateHash(), "reject leaves state");

    const auto& hostState = host.session().battle()->state();
    const auto& card = hostState.participant(0).deck.hand()[0];
    coop::Action hostAction;
    hostAction.kind = coop::ActionKind::PlayCard;
    hostAction.handToken = hostState.participant(0).deck.entryAt(0);
    hostAction.targetId = card->target() == TargetType::Enemy ? "enemy_0" : "";
    check(host.submitAction(hostAction), "host network action");
    waitFor(host, guest, [&]() {
        return guest.session().battleRevision() == host.session().battleRevision() &&
               host.session().stateHash() == guest.session().stateHash();
    });

    const auto& guestState = guest.session().battle()->state();
    const auto& guestCard = guestState.participant(1).deck.hand()[0];
    coop::Action guestAction;
    guestAction.kind = coop::ActionKind::PlayCard;
    guestAction.handToken = guestState.participant(1).deck.entryAt(0);
    guestAction.targetId = guestCard->target() == TargetType::Enemy ? "enemy_0" : "";
    check(guest.submitAction(guestAction), "guest network action");
    waitFor(host, guest, [&]() {
        return !guest.pending() &&
               host.session().stateHash() == guest.session().stateHash();
    });

    coop::Action hostEnd;
    hostEnd.kind = coop::ActionKind::EndTurn;
    check(host.submitAction(hostEnd), "host end turn");
    waitFor(host, guest, [&]() {
        return guest.session().battle()->state().participant(0).ended;
    });

    coop::Action guestEnd;
    guestEnd.kind = coop::ActionKind::EndTurn;
    check(guest.submitAction(guestEnd), "guest end turn");
    waitFor(host, guest, [&]() {
        return !guest.pending() &&
               host.session().battle()->state().turn() == 2 &&
               host.session().stateHash() == guest.session().stateHash();
    });

    guest.leave();
    waitFor(host, guest, [&]() { return host.link() == net::Link::Closed; });
    check(host.message().find("断开") != std::string::npos ||
              host.message().find("离开") != std::string::npos,
          "host sees guest leave");
}

}  // namespace

int main() {
    try {
        testProtocol();
        testSession();
        testNetwork();
        std::cout << "All co-op v2 tests passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "[FAIL] " << error.what() << "\n";
        return 1;
    }
}
