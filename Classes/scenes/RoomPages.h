#pragma once

#include "cocos2d.h"
#include "play/GameView.h"
#include "run/GameAction.h"

// 非战斗页面只在状态变化时建立。节点持有显示回调，无权写入会话。
class RoomPages final : public cocos2d::Node {
public:
    CREATE_FUNC(RoomPages);
    using View = sbire::play::GameView;
    using Click = std::function<void()>;
    std::function<void(const sbire::GameAction&)> submit;
    std::function<void(int)> reportPage;
    Click requestLeave;
    Click returnToMenu;
    Click restart;
    Click proceed;

    void render(const View& v, bool pending, const std::string& message, int report, bool summary);

private:
    void showHeader(const View& v, const std::string& message);
    void showMap(const View& v);
    void showReward(const View& v);
    void showRest(const View& v);
    void showTreasure(const View& v);
    void showResult(const View& v);
    void showReport(const View& v);
    Click choose(sbire::GameAction action);
    int reportPage_ = -1;
    bool pending_ = false;
    bool locked_ = false;
};
