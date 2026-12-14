#pragma once

#include "cocos2d.h"

namespace sbire { class BattleEngine; }

namespace sbireui {
class QueueView;

// 右上角开关和侧边抽屉共用一份队列摘要。这里只读战斗状态。
class BattleLogView : public cocos2d::Node {
public:
    CREATE_FUNC(BattleLogView);
    bool init() override;
    void refresh(const sbire::BattleEngine& engine, const QueueView& queue);

private:
    void buildButton();
    void buildPanel();
    void setOpen(bool open);
    void refreshButton();

    bool open_ = false;
    std::size_t cardCount_ = 0;
    bool pendingEnd_ = false;
    cocos2d::LayerColor* buttonBorder_ = nullptr;
    cocos2d::LayerColor* buttonBg_ = nullptr;
    cocos2d::Label* buttonLabel_ = nullptr;
    cocos2d::LayerColor* backdrop_ = nullptr;
    cocos2d::Node* panel_ = nullptr;
    cocos2d::Label* queueLabel_ = nullptr;
    cocos2d::Label* logLabel_ = nullptr;
};
}  // namespace sbireui
