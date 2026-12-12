// =============================================================================
// 文件：Classes/ui/Bar.cpp
// 职责：血条控件实现。
// 说明：用背景层和按比例缩放的填充层显示 HP 比例。
// 调用关系：被 BattleScene（玩家血条）和 EnemyWidget（敌人血条）创建。
// =============================================================================

#include "ui/Bar.h"

#include <algorithm>
#include <new>

namespace sbireui {

// 控件工厂：创建背景 + 填充层。
Bar* Bar::create(float width, float height, const cocos2d::Color4B& fillColor) {
    auto* bar = new (std::nothrow) Bar();
    if (bar && bar->initWith(width, height, fillColor)) {
        bar->autorelease();
        return bar;
    }
    CC_SAFE_DELETE(bar);
    return nullptr;
}

bool Bar::initWith(float width, float height, const cocos2d::Color4B& fillColor) {
    if (!cocos2d::Node::init()) {
        return false;
    }

    setContentSize(cocos2d::Size(width, height));
    setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));

    auto* background =
        cocos2d::LayerColor::create(cocos2d::Color4B(12, 10, 16, 220), width, height);
    background->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    addChild(background);

    fill_ = cocos2d::LayerColor::create(fillColor, width, height);
    fill_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    fill_->setPosition(cocos2d::Vec2(0.0f, 0.0f));
    addChild(fill_);

    return true;
}

// 按比例缩放填充层宽度；ratio 自动夹在 [0,1]。
void Bar::setRatio(float ratio) {
    if (fill_ == nullptr) {
        return;
    }
    ratio = std::max(0.0f, std::min(1.0f, ratio));
    fill_->setScaleX(ratio);
}

}  // namespace sbireui
