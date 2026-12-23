#pragma once

#include <string>

#include "cocos2d.h"
#include "net/CoopPeer.h"

// 只负责连接与大厅，开局后将通信端点移交给 GameScene。
class CoopScene final : public cocos2d::Scene {
public:
    CREATE_FUNC(CoopScene);
    bool init() override;
    void update(float dt) override;
    void onExit() override;

private:
    using View = sbire::coop::View;
    enum class Entry { Choose, Host, Join };
    struct RoomForm {
        std::string nickname = "旅人";
        std::string port = "32172";
    };

    void rebuild();
    void selectEntry(Entry entry);
    void showEntry();
    void showConnect();
    void showLobby(const View& v);
    void returnToMenu();
    void send(sbire::coop::Action action);

    std::unique_ptr<sbire::net::CoopPeer> peer_;
    cocos2d::Node* content_ = nullptr;
    Entry entry_ = Entry::Choose;
    RoomForm hostForm_;
    RoomForm joinForm_;
    std::string address_;
    std::string message_;
    sbire::net::Link link_ = sbire::net::Link::Idle;
    int revision_ = -1;
    bool pending_ = false;
    bool leaving_ = false;
};
