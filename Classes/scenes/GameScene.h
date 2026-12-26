#pragma once

#include <memory>

#include "cocos2d.h"
#include "play/IGamePort.h"

namespace sbireui {
class BattlePage;
}

// 每局只创建一次。大厅移交连接，或由主菜单创建本地入口，换页不销毁入口。
class GameScene final : public cocos2d::Scene {
public:
    static GameScene* create(std::unique_ptr<sbire::play::IGamePort> port);
    static GameScene* solo(sbire::CharacterId character);
    void onExit() override;
    void update(float dt) override;

private:
    void send(const sbire::play::Input& input);
    void rebuild();
    void updateBackground(const std::string& bgKey);
    void showDeck();
    void requestLeave();
    void returnToMenu();

    std::unique_ptr<sbire::play::IGamePort> port_;
    cocos2d::Node* bgNode_ = nullptr;
    cocos2d::Node* content_ = nullptr;
    cocos2d::Node* confirmation_ = nullptr;
    sbireui::BattlePage* battle_ = nullptr;
    std::string bgKey_;
    int revision_ = -1;
    int report_ = -1;
    bool summary_ = false;
    bool interrupted_ = false;
    bool pending_ = false;
    bool leaving_ = false;
    std::string message_;
};
