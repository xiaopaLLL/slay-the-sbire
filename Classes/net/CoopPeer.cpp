#include "net/CoopPeer.h"

#include <random>
#include <utility>
#include <vector>

#include "core/BattleTypes.h"
#include "net/CoopProtocol.h"

namespace sbire::net {

void CoopPeer::reset() {
    wire_.close();
    session_.reset();
    link_ = Link::Idle;
    hosting_ = false;
    hello_ = false;
    pending_ = false;
    seat_ = 0;
    nextSeq_ = 1;
    addresses_.clear();
    message_.clear();
}

void CoopPeer::bump() {
    ++revision_;
}

bool CoopPeer::host(const std::string& nickname, int port) {
    reset();
    std::string error;
    if (!wire_.host(port, error)) {
        message_ = error;
        bump();
        return false;
    }
    session_ = std::make_unique<coop::CoopSession>(0, true, nickname);
    hosting_ = true;
    seat_ = 0;
    link_ = Link::Idle;
    addresses_ = wire_.addresses();
    bump();
    return true;
}

bool CoopPeer::join(const std::string& nickname, const std::string& address, int port) {
    reset();
    std::string error;
    if (!wire_.join(address, port, error)) {
        message_ = error;
        bump();
        return false;
    }
    session_ = std::make_unique<coop::CoopSession>(1, false, nickname);
    hosting_ = false;
    seat_ = 1;
    link_ = Link::Joining;
    bump();
    return true;
}

bool CoopPeer::inBattle() const {
    return session_ && session_->started();
}

bool CoopPeer::canStart() const {
    return session_ && session_->canStart();
}

void CoopPeer::update() {
    if (!session_ || link_ == Link::Closed) {
        return;
    }

    std::vector<Packet> packets;
    std::string error;
    if (!wire_.poll(packets, error)) {
        disconnect(error);
        return;
    }

    if (!hosting_ && link_ == Link::Joining && wire_.connected() && !hello_) {
        Packet hello;
        hello.type = Message::Hello;
        hello.name = session_->lobby().players[1].name;
        hello.protocol = kProtocol;
        hello_ = send(hello);
    }

    for (const auto& packet : packets) {
        if (!receive(packet)) {
            disconnect(message_.empty() ? "连接已中断" : message_);
            return;
        }
    }
}

bool CoopPeer::send(const Packet& packet) {
    if (!wire_.connected()) {
        return false;
    }
    return wire_.send(packet);
}

bool CoopPeer::sendLobby() {
    if (!session_ || !wire_.connected()) {
        return false;
    }
    Packet packet;
    packet.type = Message::Lobby;
    packet.protocol = kProtocol;
    const auto& lobby = session_->lobby();
    for (int i = 0; i < coop::kSeats; ++i) {
        packet.names[i] = lobby.players[i].name;
        packet.roles[i] = lobby.players[i].role;
        packet.readies[i] = lobby.players[i].ready;
    }
    return send(packet);
}

bool CoopPeer::setRole(int role) {
    if (!session_ || !session_->setRole(role)) {
        return false;
    }
    if (hosting_) {
        sendLobby();
    } else {
        Packet packet;
        packet.type = Message::LobbyUpdate;
        packet.seat = seat_;
        packet.name = session_->lobby().players[seat_].name;
        packet.role = role;
        packet.ready = session_->lobby().players[seat_].ready;
        send(packet);
    }
    bump();
    return true;
}

bool CoopPeer::setReady(bool ready) {
    if (!session_ || !session_->setReady(ready)) {
        return false;
    }
    if (hosting_) {
        sendLobby();
    } else {
        Packet packet;
        packet.type = Message::LobbyUpdate;
        packet.seat = seat_;
        packet.name = session_->lobby().players[seat_].name;
        packet.role = session_->lobby().players[seat_].role;
        packet.ready = session_->lobby().players[seat_].ready;
        send(packet);
    }
    bump();
    return true;
}

bool CoopPeer::start() {
    if (!hosting_ || !session_ || !session_->canStart()) {
        return false;
    }
    const auto config = session_->makeStartConfig(std::random_device{}());
    if (!session_->start(config)) {
        message_ = "战斗初始化失败";
        bump();
        return false;
    }
    nextSeq_ = 1;
    pending_ = false;

    Packet packet;
    packet.type = Message::Start;
    packet.seed = config.seed;
    packet.roles = config.roles;
    packet.names = config.names;
    send(packet);
    bump();
    return true;
}

bool CoopPeer::applyHostAction(const coop::Action& action, bool notifyGuest) {
    if (!session_) {
        return false;
    }
    CommandResult result;
    if (!session_->submitAction(action, result)) {
        message_ = result.reason;
        if (notifyGuest) {
            Packet reject;
            reject.type = Message::Reject;
            reject.text = message_;
            send(reject);
        }
        bump();
        return false;
    }

    const int seq = nextSeq_++;
    Packet packet;
    packet.type = Message::Action;
    packet.seq = seq;
    packet.seat = action.seat;
    packet.actionKind = static_cast<int>(action.kind);
    packet.handToken = action.handToken;
    packet.targetId = action.targetId;
    send(packet);

    Packet hash;
    hash.type = Message::Hash;
    hash.seq = seq;
    hash.hash = session_->stateHash();
    send(hash);
    message_.clear();
    bump();
    return true;
}

bool CoopPeer::submitAction(coop::Action action) {
    if (!session_ || !session_->started()) {
        return false;
    }
    action.seat = hosting_ ? 0 : 1;
    if (hosting_) {
        return applyHostAction(action, false);
    }
    if (pending_) {
        return false;
    }
    Packet packet;
    packet.type = Message::ActionRequest;
    packet.seat = seat_;
    packet.actionKind = static_cast<int>(action.kind);
    packet.handToken = action.handToken;
    packet.targetId = action.targetId;
    if (!send(packet)) {
        message_ = "发送失败";
        bump();
        return false;
    }
    pending_ = true;
    bump();
    return true;
}

bool CoopPeer::receive(const Packet& packet) {
    switch (packet.type) {
        case Message::Hello:
            if (hosting_ && link_ != Link::Active) {
                session_->setPlayer(1, packet.name, -1, false);
                Packet welcome;
                welcome.type = Message::Welcome;
                welcome.seat = 1;
                send(welcome);
                link_ = Link::Active;
                sendLobby();
                bump();
            }
            return true;

        case Message::Welcome:
            if (!hosting_) {
                link_ = Link::Active;
                bump();
            }
            return true;

        case Message::Lobby:
            if (!hosting_) {
                for (int i = 0; i < coop::kSeats; ++i) {
                    session_->setPlayer(i, packet.names[i], packet.roles[i], packet.readies[i]);
                }
                bump();
            }
            return true;

        case Message::LobbyUpdate:
            if (hosting_ && packet.seat >= 0 && packet.seat < coop::kSeats) {
                session_->setPlayer(packet.seat, packet.name, packet.role, packet.ready);
                sendLobby();
                bump();
            }
            return true;

        case Message::Start:
            if (!hosting_) {
                coop::StartConfig config;
                config.seed = packet.seed;
                config.roles = packet.roles;
                config.names = packet.names;
                if (!session_->start(config)) {
                    message_ = "战斗初始化失败";
                    return false;
                }
                nextSeq_ = 1;
                pending_ = false;
                bump();
            }
            return true;

        case Message::ActionRequest:
            if (hosting_) {
                coop::Action action;
                action.kind = static_cast<coop::ActionKind>(packet.actionKind);
                action.seat = packet.seat;
                action.handToken = packet.handToken;
                action.targetId = packet.targetId;
                applyHostAction(action, true);
            }
            return true;

        case Message::Action:
            if (!hosting_) {
                if (packet.seq != nextSeq_) {
                    message_ = "动作顺序不一致";
                    return false;
                }
                coop::Action action;
                action.kind = static_cast<coop::ActionKind>(packet.actionKind);
                action.seat = packet.seat;
                action.handToken = packet.handToken;
                action.targetId = packet.targetId;
                CommandResult result;
                if (!session_->submitAction(action, result)) {
                    message_ = result.reason.empty() ? "动作结算失败" : result.reason;
                    return false;
                }
                ++nextSeq_;
                pending_ = false;
                bump();
            }
            return true;

        case Message::Hash:
            if (!hosting_ && !packet.hash.empty() && packet.hash != session_->stateHash()) {
                message_ = "双方状态不一致，已停止本局";
                return false;
            }
            return true;

        case Message::Reject:
            if (!hosting_) {
                pending_ = false;
                message_ = packet.text;
                bump();
            }
            return true;

        case Message::Leave:
            message_ = "对方已离开房间";
            return false;

        case Message::Ping:
            return true;
    }
    return true;
}

void CoopPeer::disconnect(const std::string& reason) {
    if (link_ == Link::Closed) {
        return;
    }
    message_ = reason;
    link_ = Link::Closed;
    pending_ = false;
    wire_.close();
    bump();
}

void CoopPeer::leave() {
    if (wire_.connected()) {
        Packet packet;
        packet.type = Message::Leave;
        send(packet);
    }
    wire_.close();
    link_ = Link::Closed;
    pending_ = false;
    bump();
}

}  // namespace sbire::net
