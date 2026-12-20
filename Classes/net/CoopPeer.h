#pragma once

#include <functional>
#include <memory>
#include <string>

#include "coop/CoopSession.h"
#include "net/LanTransport.h"

namespace sbire::net {

enum class Link { Idle, Joining, Active, Closed };

// 只负责联机数据交换和顺序；规则由每个客户端的本地 BattleEngine 执行。
class CoopPeer {
public:
    bool host(const std::string& nickname, int port);
    bool join(const std::string& nickname, const std::string& address, int port);
    void update();
    void leave();

    bool setRole(int role);
    bool setReady(bool ready);
    bool start();
    bool submitAction(coop::Action action);

    Link link() const { return link_; }
    bool hosting() const { return hosting_; }
    int seat() const { return seat_; }
    bool pending() const { return pending_; }
    bool inBattle() const;
    bool hasSession() const { return session_ != nullptr; }
    bool canStart() const;
    const std::string& message() const { return message_; }
    int revision() const { return revision_; }
    int port() const { return wire_.port(); }
    const std::string& localAddresses() const { return addresses_; }
    coop::CoopSession& session() { return *session_; }
    const coop::CoopSession& session() const { return *session_; }

private:
    void reset();
    bool send(const Packet& packet);
    bool sendLobby();
    void disconnect(const std::string& reason);
    bool receive(const Packet& packet);
    bool applyHostAction(const coop::Action& action, bool notifyGuest);
    void bump();

    LanTransport wire_;
    std::unique_ptr<coop::CoopSession> session_;
    Link link_ = Link::Idle;
    bool hosting_ = false;
    bool hello_ = false;
    bool pending_ = false;
    int seat_ = 0;
    int nextSeq_ = 1;
    int revision_ = 0;
    std::string addresses_;
    std::string message_;
};

}  // namespace sbire::net
