#pragma once

#include <chrono>
#include <functional>
#include <memory>

#include "coop/CoopSession.h"
#include "net/LanTransport.h"

namespace sbire::net {

enum class Link { Idle, Joining, Active, Finished, Closed };

// 界面、无窗口联调共用这一入口。只有房主持有规则，两个座位都只读本人 View。
class CoopPeer {
public:
    bool host(std::string nickname, int port, std::uint32_t seed);
    bool join(std::string nickname, const std::string& address, int port);
    void update();
    bool submit(coop::Action action);
    void leave();

    Link link() const {
        return link_;
    }
    bool pending() const {
        return pending_ != 0;
    }
    bool hosting() const {
        return session_ != nullptr;
    }
    const coop::View& view() const {
        return view_;
    }
    const std::string& message() const {
        return message_;
    }
    int port() const {
        return wire_.port();
    }
    const std::string& localAddresses() const {
        return addresses_;
    }

    // 仅在新出牌或进入下一轮时回调。一个网络帧可带回多次操作，逐次通知表现层。
    std::function<void(const coop::View&)> onBattleEvent;

private:
    void adopt(coop::View next);
    void reset();
    void disconnect(std::string reason);
    bool receive(const Packet& packet);
    bool publish(int ack = 0, std::string reason = {});
    bool dispatch(int seat, const coop::Command& command);
    void reject(const std::string& reason);

    LanTransport wire_;
    std::unique_ptr<coop::CoopSession> session_;
    coop::View view_;
    Link link_ = Link::Idle;
    bool joined_ = false;
    bool helloSent_ = false;
    std::chrono::steady_clock::time_point handshake_{};
    int serial_ = 0;
    int hoverSerial_ = 0;
    int pending_ = 0;
    std::string nickname_;
    std::string addresses_;
    std::string message_;
};

}  // namespace sbire::net
