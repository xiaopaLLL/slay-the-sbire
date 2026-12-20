#pragma once

#include <string>

#include "cocos2d.h"
#include "net/CoopPeer.h"

namespace sbireui {
class CoopBattleView;
}

// 同一个场景持有整局连接。地图、战斗和领奖只换内容，单机 GameSession 不参与。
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
    void showHeader(const View& v);
    void showMap(const View& v);
    void showChoices(const View& v);
    void showResult(const View& v);
    void showReport(const View& v);
    void reportPage(int page);
    void requestLeave();
    void returnToMenu();
    void send(sbire::coop::Action action);

    sbire::net::CoopPeer peer_;
    cocos2d::Node* content_ = nullptr;
    cocos2d::Node* confirmation_ = nullptr;
    sbireui::CoopBattleView* battle_ = nullptr;
    Entry entry_ = Entry::Choose;
    RoomForm hostForm_;
    RoomForm joinForm_;
    std::string address_;
    std::string message_;
    sbire::net::Link link_ = sbire::net::Link::Idle;
    int reportPage_ = -1;
    int step_ = -1;
    int turn_ = 0;
    int revision_ = -1;
    bool pending_ = false;
    bool leaving_ = false;
    bool inRun_ = false;
};
