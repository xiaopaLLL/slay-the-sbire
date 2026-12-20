#include "net/LanTransport.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>

// IP Helper 需要上面两个头文件提供的套接字类型。
#include <iphlpapi.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <utility>

namespace sbire::net {
namespace {
using Clock = std::chrono::steady_clock;

#ifdef _WIN32
using Socket = SOCKET;
using Length = int;
constexpr Socket kInvalid = INVALID_SOCKET;
bool blocked() {
    const int e = WSAGetLastError();
    return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS;
}
bool configure(Socket socket) {
    u_long enabled = 1;
    return ioctlsocket(socket, FIONBIO, &enabled) == 0;
}
void release(Socket& s) {
    if (s != kInvalid)
        closesocket(s);
    s = kInvalid;
}
#else
using Socket = int;
using Length = socklen_t;
constexpr Socket kInvalid = -1;
bool blocked() {
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS;
}
bool configure(Socket socket) {
    const int flags = fcntl(socket, F_GETFL, 0);
    return flags != -1 && fcntl(socket, F_SETFL, flags | O_NONBLOCK) == 0;
}
void release(Socket& s) {
    if (s != kInvalid)
        ::close(s);
    s = kInvalid;
}
#endif

void lowLatency(Socket socket) {
    const int enabled = 1;
    setsockopt(socket, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&enabled),
               sizeof(enabled));
#if defined(SO_NOSIGPIPE)
    setsockopt(socket, SOL_SOCKET, SO_NOSIGPIPE, &enabled, sizeof(enabled));
#endif
}

int writeBytes(Socket s, const std::string& data) {
#ifdef MSG_NOSIGNAL
    constexpr int flags = MSG_NOSIGNAL;
#else
    constexpr int flags = 0;
#endif
    return static_cast<int>(::send(s, data.data(), static_cast<int>(data.size()), flags));
}

int checkConnect(Socket s) {
#ifdef _WIN32
    fd_set ready, errors;
    FD_ZERO(&ready);
    FD_ZERO(&errors);
    FD_SET(s, &ready);
    FD_SET(s, &errors);
    timeval immediate{};
    const int result = ::select(0, nullptr, &ready, &errors, &immediate);
#else
    pollfd fd{s, POLLOUT, 0};
    const int result = ::poll(&fd, 1, 0);
#endif
    if (result <= 0)
        return result;
    int status = 0;
    Length len = sizeof(status);
    return getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&status), &len) == 0 &&
                   status == 0
               ? 1
               : -1;
}

bool fail(std::string& out, const char* message) {
    out = message;
    return false;
}

}  // namespace

struct LanTransport::Impl {
    Socket listener = kInvalid;
    Socket peer = kInvalid;
    bool started = true;
    bool connecting = false;
    int boundPort = 0;
    std::string outgoing;
    std::string incoming;
    Clock::time_point lastReceive;
    Clock::time_point lastSend;

    void begin(Socket s, bool inProgress) {
        peer = s;
        connecting = inProgress;
        lastReceive = lastSend = Clock::now();
        lowLatency(s);
    }

    bool flush() {
        if (outgoing.empty() || connecting)
            return true;
        const int n = writeBytes(peer, outgoing);
        if (n < 0 && blocked())
            return true;
        if (n <= 0)
            return false;
        outgoing.erase(0, n);
        lastSend = Clock::now();
        return true;
    }

    void acceptOne() {
        Socket candidate = ::accept(listener, nullptr, nullptr);
        if (candidate == kInvalid)
            return;
        if (!configure(candidate)) {
            release(candidate);
        } else if (peer != kInvalid) {
            Packet busy;
            busy.type = Message::Reject;
            busy.text = "房间已满或冒险已开始";
            lowLatency(candidate);
            writeBytes(candidate, encode(busy));
            release(candidate);
        } else {
            begin(candidate, false);
        }
    }
};

LanTransport::LanTransport() : impl_(std::make_unique<Impl>()) {
#ifdef _WIN32
    WSADATA data{};
    impl_->started = WSAStartup(MAKEWORD(2, 2), &data) == 0;
#endif
}

LanTransport::~LanTransport() {
    close();
#ifdef _WIN32
    if (impl_->started)
        WSACleanup();
#endif
}

void LanTransport::closePeer() {
    auto& s = *impl_;
    release(s.peer);
    s.connecting = false;
    s.incoming.clear();
    s.outgoing.clear();
}

void LanTransport::close() {
    closePeer();
    release(impl_->listener);
    impl_->boundPort = 0;
}

bool LanTransport::connected() const {
    return impl_->peer != kInvalid && !impl_->connecting;
}

int LanTransport::port() const {
    return impl_->boundPort;
}

std::string LanTransport::addresses() const {
    std::string list;
    auto append = [&list](const sockaddr* address) {
        if (!address || address->sa_family != AF_INET)
            return;
        const auto* ip = reinterpret_cast<const sockaddr_in*>(address);
        if ((ntohl(ip->sin_addr.s_addr) >> 24) == 127)
            return;
        char name[INET_ADDRSTRLEN]{};
        if (!inet_ntop(AF_INET, &ip->sin_addr, name, sizeof(name)))
            return;
        if (!list.empty())
            list += "  /  ";
        list += name;
    };
#ifdef _WIN32
    ULONG bytes = 16384;
    std::vector<unsigned char> data(bytes);
    const ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    for (int i = 0; i < 3; ++i) {
        auto* first = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(data.data());
        const auto result = GetAdaptersAddresses(AF_INET, flags, nullptr, first, &bytes);
        if (result == ERROR_BUFFER_OVERFLOW) {
            data.resize(bytes);
            continue;
        }
        if (result == NO_ERROR) {
            for (auto* a = first; a; a = a->Next) {
                if (a->OperStatus != IfOperStatusUp)
                    continue;
                for (auto* ip = a->FirstUnicastAddress; ip; ip = ip->Next)
                    append(ip->Address.lpSockaddr);
            }
        }
        break;
    }
#else
    ifaddrs* first = nullptr;
    if (getifaddrs(&first) == 0) {
        for (auto* a = first; a; a = a->ifa_next) {
            if ((a->ifa_flags & IFF_UP) != 0)
                append(a->ifa_addr);
        }
        freeifaddrs(first);
    }
#endif
    return list.empty() ? "127.0.0.1（仅本机）" : list;
}

bool LanTransport::host(int port, std::string& error) {
    close();
    if (!impl_->started)
        return fail(error, "网络初始化失败");
    // 端口 0 仅供测试让操作系统分配空闲端口。
    if (port < 0 || port > 65535)
        return fail(error, "端口应在 1 到 65535 之间");
    auto& listener = impl_->listener;
    listener = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == kInvalid || !configure(listener)) {
        close();
        return fail(error, "无法创建房间");
    }
#ifdef _WIN32
    const int exclusive = 1;
    setsockopt(listener, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&exclusive),
               sizeof(exclusive));
#else
    const int reuse = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(static_cast<unsigned short>(port));
    Length len = sizeof(address);
    if (::bind(listener, reinterpret_cast<sockaddr*>(&address), len) != 0 ||
        ::listen(listener, 4) != 0 ||
        getsockname(listener, reinterpret_cast<sockaddr*>(&address), &len) != 0) {
        close();
        return fail(error, "无法监听，请检查端口是否被占用");
    }
    impl_->boundPort = ntohs(address.sin_port);
    return true;
}

bool LanTransport::join(const std::string& address, int port, std::string& error) {
    close();
    if (!impl_->started)
        return fail(error, "网络初始化失败");
    if (port <= 0 || port > 65535)
        return fail(error, "端口应在 1 到 65535 之间");
    sockaddr_in server{};
    server.sin_family = AF_INET;
    server.sin_port = htons(static_cast<unsigned short>(port));
    if (inet_pton(AF_INET, address.c_str(), &server.sin_addr) != 1 ||
        server.sin_addr.s_addr == INADDR_ANY || server.sin_addr.s_addr == INADDR_BROADCAST) {
        return fail(error, "请输入房主的 IPv4 地址");
    }
    Socket s = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == kInvalid || !configure(s)) {
        release(s);
        return fail(error, "无法建立网络连接");
    }
    const bool pending = ::connect(s, reinterpret_cast<sockaddr*>(&server), sizeof(server)) != 0;
    if (pending && !blocked()) {
        release(s);
        return fail(error, "连接失败，请核对地址和端口");
    }
    impl_->boundPort = port;
    impl_->begin(s, pending);
    return true;
}

bool LanTransport::send(const Packet& packet) {
    if (!connected())
        return false;
    const auto frame = encode(packet);
    if (frame.empty() || impl_->outgoing.size() + frame.size() > kMaxMessage * 4)
        return false;
    impl_->outgoing += frame;
    return impl_->flush();
}

bool LanTransport::poll(std::vector<Packet>& packets, std::string& error) {
    auto& s = *impl_;
    if (s.listener != kInvalid)
        s.acceptOne();
    if (s.peer == kInvalid)
        return true;
    const auto now = Clock::now();
    if (s.connecting) {
        const int status = checkConnect(s.peer);
        if (status < 0 || now - s.lastReceive > std::chrono::seconds(8)) {
            return fail(error, "无法连接，请核对地址、端口和房间状态");
        }
        if (status == 0)
            return true;
        s.connecting = false;
    }

    std::array<char, 8192> chunk;
    // 每次更新限制处理量，避免在等待网络时卡住渲染线程。
    for (int reads = 0; reads < 16 && packets.size() < 64; ++reads) {
        const int n =
            static_cast<int>(::recv(s.peer, chunk.data(), static_cast<int>(chunk.size()), 0));
        if (n < 0 && blocked())
            break;
        if (n <= 0)
            return fail(error, "对方已断开连接");
        s.lastReceive = now;
        s.incoming.append(chunk.data(), n);
        for (;;) {
            Packet next;
            const auto status = readPacket(s.incoming, next);
            if (status == ReadStatus::Invalid)
                return fail(error, "消息格式或内容不兼容");
            if (status == ReadStatus::Incomplete)
                break;
            if (next.type != Message::Ping)
                packets.push_back(std::move(next));
        }
    }
    if (now - s.lastReceive > std::chrono::seconds(25))
        return fail(error, "连接超时");
    if (s.outgoing.empty() && now - s.lastSend > std::chrono::seconds(3)) {
        s.outgoing = encode(Packet{});
    }
    return s.flush() || fail(error, "网络发送失败");
}

}  // namespace sbire::net
