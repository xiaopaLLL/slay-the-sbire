#pragma once

#include <string>

#include "cocos2d.h"
#include "net/CoopPeer.h"

namespace sbireui {
class CoopBattleView;
}

// 联机 v2.0：房间、选角、准备和一场共享战斗。
// 本场景只把 Action 交给 CoopPeer；规则由每个客户端的本地 BattleEngine 执行。
class CoopScene final : public cocos2d::Scene {
public:
    CREATE_FUNC(CoopScene);
    bool init() override;
    void update(float dt) override;
    void onExit() override;

private:
    enum class Entry { Choose, Host, Join };
    struct Form {
        std::string nickname = "旅人";
        std::string port = "32172";
        std::string address;
    };

    void rebuild();
    void showEntry();
    void showConnect();
    void showJoining();
    void showLobby();
    void showBattle();
    void returnToMenu();

    sbire::net::CoopPeer peer_;
    cocos2d::Node* content_ = nullptr;
    sbireui::CoopBattleView* battle_ = nullptr;
    Entry entry_ = Entry::Choose;
    Form hostForm_;
    Form joinForm_;
    std::string message_;
    int seenRevision_ = -1;
    bool leaving_ = false;
    bool dirty_ = false;
};
