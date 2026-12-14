#pragma once

#include "cocos2d.h"
#include "ui/UnitViewData.h"

namespace sbireui {
class Bar;

// 头顶信息栏。敌人比玩家多一行行动意图。
class UnitInfoBar : public cocos2d::Node {
public:
    static UnitInfoBar* create(const UnitViewData& data);
    void refresh(const UnitViewData& data);
    void setHighlighted(bool highlighted);

private:
    void build(bool ally);
    void showIntent(const UnitViewData& data);
    void showStatus(const UnitViewData& data);

    cocos2d::LayerColor* border_ = nullptr;
    cocos2d::Label* name_ = nullptr;
    cocos2d::Label* hp_ = nullptr;
    cocos2d::Label* status_ = nullptr;
    cocos2d::Label* intent_ = nullptr;
    Bar* hpBar_ = nullptr;
};
}  // namespace sbireui
