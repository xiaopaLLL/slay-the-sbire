#include "ui/Bar.h"

#include <algorithm>
#include <new>

namespace sbireui {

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

void Bar::setRatio(float ratio) {
    if (fill_ == nullptr) {
        return;
    }
    ratio = std::max(0.0f, std::min(1.0f, ratio));
    fill_->setScaleX(ratio);
}

}  // namespace sbireui
