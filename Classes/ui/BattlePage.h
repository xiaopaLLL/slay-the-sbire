#pragma once

#include "cocos2d.h"
#include "play/IGamePort.h"

namespace sbireui {
class BattleBoardView;
class BattleHUD;
class BattleLogView;
class HandView;
class QueueView;

// 一套战斗交互。最新状态用于提交，棋盘和日志跟随已确认的播放进度。
class BattlePage final : public cocos2d::Node {
public:
    using View = sbire::play::GameView;
    CREATE_FUNC(BattlePage);
    bool init() override;
    void start(const View& view, bool pending, const std::string& message);
    // 返回是否还有演出；离开战斗时由 GameScene 等最后一步完成再切页。
    bool present(const View& latest, sbire::play::PortUpdate& update, float dt);
    void clearHover();

    std::function<void(const sbire::play::Input&)> submit;
    std::function<void()> leave;

private:
    void refreshControls();
    void attachCard(const sbire::play::BattleStep& step);
    void showFront();
    void refreshBoard();
    bool acceptingInput() const;
    void showPreview(const std::string& id);
    void hover(cocos2d::Vec2 point);
    void selectCard(int token);
    void play(const std::string& target);

    View latest_;
    sbire::play::BattlePlayback playback_;
    float pause_ = 0;
    BattleBoardView* board_ = nullptr;
    BattleHUD* hud_ = nullptr;
    BattleLogView* log_ = nullptr;
    HandView* hand_ = nullptr;
    QueueView* queue_ = nullptr;
    cocos2d::Node* controls_ = nullptr;
    cocos2d::Node* preview_ = nullptr;
    int selected_ = -1;
    int hovered_ = -1;
    bool pending_ = false;
    bool controlsDirty_ = false;
    std::string message_;
};

}  // namespace sbireui
