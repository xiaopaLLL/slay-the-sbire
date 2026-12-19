#pragma once

#include <memory>
#include <string>
#include <vector>

#include "net/CoopProtocol.h"

namespace sbire::net {

// 一个监听端和至多一个参与者。全部套接字非阻塞，每帧只处理有限的数据量。
// 系统头文件留在 .cpp，避免 WinSock 与 Cocos 头文件互相污染。
class LanTransport {
public:
    LanTransport();
    ~LanTransport();

    bool host(int port, std::string& error);
    bool join(const std::string& address, int port, std::string& error);
    int port() const;
    std::string addresses() const;
    bool connected() const;
    void closePeer();
    void close();
    bool send(const Packet& packet);
    // 即使本次读取尾随 EOF，也必须先处理已完整收到的终局通知。
    bool poll(std::vector<Packet>& packets, std::string& error);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace sbire::net
