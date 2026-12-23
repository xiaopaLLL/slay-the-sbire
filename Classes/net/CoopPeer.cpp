#include "net/CoopPeer.h"

#include <random>
#include <utility>

#include "coop/CoopActions.h"
#include "coop/CoopSession.h"

namespace sbire::net {
namespace {
using namespace coop;
using Clock = std::chrono::steady_clock;

bool validName(const std::string& name) {
    if (name.empty() || name.size() > 48 || name.find_first_not_of(' ') == std::string::npos) {
        return false;
    }
    int count = 0;
    for (unsigned char ch : name) {
        if (ch < 32 || ch == 127)
            return false;
        if ((ch & 0xc0) != 0x80)
            ++count;
    }
    return count >= 1 && count <= 12;
}

}  // namespace

// 连接入口只对外暴露视图和操作，规则会话的生命周期留在实现内。
CoopPeer::CoopPeer() = default;
CoopPeer::~CoopPeer() {
    leave();
}

play::PortUpdate CoopPeer::poll() {
    update();
    play::PortUpdate result;
    result.pending = pending();
    result.interrupted = link_ == Link::Closed;
    result.message = message_;
    result.steps.swap(steps_);
    return result;
}

play::Receipt CoopPeer::submit(const play::Input& input) {
    using play::Receipt;
    const auto action = coop::encodeAction(input, view_);
    if (!action || !submit(*action))
        return Receipt::Rejected;
    return hosting() ? Receipt::Accepted : Receipt::Sent;
}

void CoopPeer::reset() {
    steps_.clear();
    wire_.close();
    session_.reset();
    view_ = {};
    link_ = Link::Idle;
    joined_ = helloSent_ = false;
    handshake_ = {};
    pending_ = serial_ = hoverSerial_ = 0;
    message_.clear();
    nickname_.clear();
    addresses_.clear();
}

bool CoopPeer::host(std::string nickname, int port, std::uint32_t seed) {
    reset();
    if (!validName(nickname)) {
        message_ = "昵称长度为 1 到 12 个字";
        return false;
    }
    if (!wire_.host(port, message_))
        return false;
    auto random = std::random_device{}();
    const int room = static_cast<int>(random & 0x3fffffffu) + 1;
    session_ = std::make_unique<CoopSession>(std::move(nickname), room, seed);
    addresses_ = wire_.addresses();
    view_ = session_->view(0);
    link_ = Link::Active;
    return true;
}

bool CoopPeer::join(std::string nickname, const std::string& address, int port) {
    reset();
    if (!validName(nickname)) {
        message_ = "昵称长度为 1 到 12 个字";
        return false;
    }
    if (!wire_.join(address, port, message_))
        return false;
    nickname_ = std::move(nickname);
    link_ = Link::Joining;
    handshake_ = Clock::now();
    return true;
}

void CoopPeer::leave() {
    if (wire_.connected() && link_ != Link::Finished) {
        Packet bye;
        bye.type = Message::Leave;
        wire_.send(bye);
    }
    reset();
}

void CoopPeer::disconnect(std::string reason) {
    if (link_ == Link::Finished) {
        wire_.close();
        return;
    }
    if (session_ && session_->stage() == Stage::Lobby) {
        wire_.closePeer();
        handshake_ = {};
        if (joined_) {
            session_->leaveLobby();
            view_ = session_->view(0);
        }
        joined_ = false;
        message_ = std::move(reason);
        return;
    }
    if (view_.stage != Stage::Lobby)
        reason += "，未收到最终战果";
    reset();
    link_ = Link::Closed;
    message_ = std::move(reason);
}

void CoopPeer::reject(const std::string& reason) {
    Packet error;
    error.type = Message::Reject;
    error.text = reason;
    wire_.send(error);
    disconnect(reason);
}

void CoopPeer::adopt(View next) {
    // 只有载入获确认后才允许出牌。同一场内整局牌组不变，客机沿用本席载入时的资料。
    if (!session_ && next.stage == Stage::Battle && next.node == view_.node &&
        (view_.stage == Stage::Loading || view_.stage == Stage::Battle))
        next.ownDeck = std::move(view_.ownDeck);
    play::collectStep(view_, next, steps_);
    view_ = std::move(next);
}

bool CoopPeer::publish(int ack, std::string reason) {
    // 两座的战斗日志是同一份公开记录。用本机上一次确认的位置生成客机增量。
    Packet update;
    if (joined_)
        update = snapshot(view_, session_->view(1));
    adopt(session_->view(0));
    if (terminal(view_.stage))
        link_ = Link::Finished;
    if (!joined_)
        return true;
    update.ack = ack;
    update.text = std::move(reason);
    if (wire_.send(update))
        return true;
    disconnect("无法发送战况");
    return false;
}

bool CoopPeer::dispatch(int seat, const Command& command) {
    const auto before = session_->revision();
    const auto result = session_->submit(seat, command);
    if (command.action.op == Op::Hover) {
        if (!result.ok)
            return false;
        // 展示和清除走同一条有序连接，不进入出牌队列、不重复触发画面事件。
        if (seat == 1) {
            view_.preview = session_->previewFor(0);
        } else {
            Packet hover;
            hover.type = Message::Preview;
            hover.view.room = view_.room;
            hover.view.step = view_.step;
            hover.view.turn = view_.turn;
            hover.text = session_->previewFor(1);
            if (!wire_.send(hover)) {
                disconnect("连接中断");
                return false;
            }
        }
        return true;
    }
    if (seat == 0) {
        message_ = result.reason;
        if (session_->revision() != before)
            publish();
    } else {
        // 拒绝或重复的命令也要回执，避免客人一直等待。
        publish(command.number, result.reason);
    }
    return result.ok;
}

bool CoopPeer::submit(Action action) {
    const bool preview = action.op == Op::Hover;
    if (link_ != Link::Active || (!preview && pending()))
        return false;
    const Command cmd = view_.command(preview ? ++hoverSerial_ : ++serial_, action);
    if (session_) {
        // 先处理此刻已经抵达的完整远端命令。保留本次点击时的步骤与轮次做过期检测。
        update();
        if (link_ != Link::Active)
            return false;
        return dispatch(0, cmd);
    }
    Packet request;
    request.type = Message::Action;
    request.command = cmd;
    if (!wire_.send(request)) {
        disconnect("发送失败");
        return false;
    }
    if (!preview) {
        pending_ = cmd.number;
        message_.clear();
    }
    return true;
}

bool CoopPeer::receive(const Packet& packet) {
    if (packet.type == Message::Leave) {
        disconnect(session_ ? "队友已离开" : "房主已关闭房间");
        return false;
    }
    if (packet.type == Message::Reject && !session_) {
        disconnect(packet.text);
        return false;
    }
    if (packet.protocol != kProtocol || packet.rules != kRules || packet.content != kContent) {
        reject("联机版本不一致，请使用同一版游戏");
        return false;
    }
    if (session_) {
        if (!joined_ && packet.type == Message::Join && validName(packet.text) &&
            session_->join(packet.text)) {
            joined_ = true;
            message_.clear();
            return publish();
        }
        if (joined_ && packet.type == Message::Action) {
            dispatch(1, packet.command);
            return wire_.connected();
        }
    } else if (packet.type == Message::Snapshot && packet.view.self == 1 &&
               (!joined_ || packet.view.room == view_.room)) {
        if (packet.ack > 0 && pending_ == packet.ack) {
            pending_ = 0;
            message_ = packet.text;
        }
        if (!joined_ || packet.view.revision > view_.revision) {
            if (view_.step != packet.view.step && packet.ack == 0)
                message_.clear();
            // 必须先排除旧版本，重复回执不能再次追加日志或播放动画。
            View next;
            if (!restoreLog(view_, packet, next)) {
                disconnect("战斗日志顺序不一致");
                return false;
            }
            adopt(std::move(next));
            joined_ = true;
            link_ = terminal(view_.stage) ? Link::Finished : Link::Active;
            if (link_ == Link::Finished)
                pending_ = 0;
        }
        return true;
    } else if (packet.type == Message::Preview && joined_) {
        if (packet.view.room == view_.room && packet.view.step == view_.step &&
            packet.view.turn == view_.turn && view_.stage == Stage::Battle) {
            view_.preview = packet.text;
        }
        return true;
    }
    reject("房间消息不兼容");
    return false;
}

void CoopPeer::update() {
    if (link_ == Link::Idle || link_ == Link::Closed)
        return;
    if (link_ == Link::Finished && !wire_.connected())
        return;
    std::vector<Packet> packets;
    std::string error;
    const bool ok = wire_.poll(packets, error);
    for (const auto& packet : packets) {
        if (link_ == Link::Finished)
            break;
        if (!receive(packet))
            return;
    }
    if (!ok) {
        disconnect(error);
        return;
    }
    if (!wire_.connected() || joined_)
        return;
    if (session_) {
        if (handshake_ == Clock::time_point{})
            handshake_ = Clock::now();
    } else if (!helloSent_) {
        Packet hello;
        hello.type = Message::Join;
        hello.text = nickname_;
        helloSent_ = wire_.send(hello);
        if (!helloSent_) {
            disconnect("加入失败");
            return;
        }
    }
    if (Clock::now() - handshake_ > std::chrono::seconds(10))
        disconnect("加入房间超时");
}

}  // namespace sbire::net
