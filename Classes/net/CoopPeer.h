#pragma once

#include <chrono>
#include <memory>

#include "coop/CoopTypes.h"
#include "net/LanTransport.h"
#include "play/IGamePort.h"

namespace sbire::coop {
class CoopSession;
}

namespace sbire::net {

enum class Link { Idle, Joining, Active, Finished, Closed };

// 界面、无窗口联调共用这一入口。只有房主持有规则，两个座位都只读本人 View。
class CoopPeer final : public play::IGamePort {
public:
    CoopPeer();
    ~CoopPeer() override;
    play::Receipt submit(const play::Input& input) override;
    play::PortUpdate poll() override;

    bool host(std::string nickname, int port, std::uint32_t seed);
    bool join(std::string nickname, const std::string& address, int port);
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
    const coop::View& view() const override {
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

private:
    void update();
    void adopt(coop::View next);
    void reset();
    void disconnect(std::string reason);
    bool receive(const Packet& packet);
    bool publish(int ack = 0, std::string reason = {});
    bool dispatch(int seat, const coop::Command& command);
    void reject(const std::string& reason);

    std::vector<play::BattleStep> steps_;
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
