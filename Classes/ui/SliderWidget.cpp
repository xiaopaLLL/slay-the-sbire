#include "ui/SliderWidget.h"

#include <algorithm>
#include <new>
#include <utility>

#include "ui/Theme.h"

namespace sbireui {
namespace {

constexpr float kControlHeight = 30.0f;
constexpr float kTrackHeight = 8.0f;
constexpr float kKnobSize = 18.0f;
constexpr float kTouchPaddingX = 12.0f;

float clampUnit(float value) {
    return std::max(0.0f, std::min(1.0f, value));
}

}  // namespace

SliderWidget* SliderWidget::create(float width, float initialValue, Callback onChanged,
                                   Callback onReleased) {
    auto* widget = new (std::nothrow) SliderWidget();
    if (widget &&
        widget->initWith(width, initialValue, std::move(onChanged), std::move(onReleased))) {
        widget->autorelease();
        return widget;
    }
    CC_SAFE_DELETE(widget);
    return nullptr;
}

bool SliderWidget::initWith(float width, float initialValue, Callback onChanged,
                            Callback onReleased) {
    if (!cocos2d::Node::init()) {
        return false;
    }

    trackWidth_ = std::max(40.0f, width);
    value_ = clampUnit(initialValue);
    onChanged_ = std::move(onChanged);
    onReleased_ = std::move(onReleased);

    setContentSize(cocos2d::Size(trackWidth_, kControlHeight));
    setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));

    const float trackY = (kControlHeight - kTrackHeight) * 0.5f;

    trackBg_ = cocos2d::LayerColor::create(cocos2d::Color4B(20, 18, 28, 255), trackWidth_,
                                           kTrackHeight);
    trackBg_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    trackBg_->setPosition(cocos2d::Vec2(0.0f, trackY));
    addChild(trackBg_);

    fillBar_ = cocos2d::LayerColor::create(kAccent, trackWidth_, kTrackHeight);
    fillBar_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    fillBar_->setPosition(cocos2d::Vec2(0.0f, trackY));
    addChild(fillBar_);

    knobBorder_ = cocos2d::LayerColor::create(kCardBorder, kKnobSize + 4.0f, kKnobSize + 4.0f);
    knobBorder_->setIgnoreAnchorPointForPosition(false);
    knobBorder_->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
    addChild(knobBorder_);

    knobCore_ = cocos2d::LayerColor::create(kText, kKnobSize, kKnobSize);
    knobCore_->setIgnoreAnchorPointForPosition(false);
    knobCore_->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
    addChild(knobCore_);

    auto* listener = cocos2d::EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = [this](cocos2d::Touch* touch, cocos2d::Event*) {
        if (!enabled_ || !isVisible()) {
            return false;
        }
        const cocos2d::Vec2 local = convertToNodeSpace(touch->getLocation());
        if (local.x >= -kTouchPaddingX && local.x <= trackWidth_ + kTouchPaddingX &&
            local.y >= 0.0f && local.y <= kControlHeight) {
            dragging_ = true;
            updateFromTouch(touch);
            return true;
        }
        return false;
    };
    listener->onTouchMoved = [this](cocos2d::Touch* touch, cocos2d::Event*) {
        if (dragging_) {
            updateFromTouch(touch);
        }
    };
    listener->onTouchEnded = [this](cocos2d::Touch*, cocos2d::Event*) {
        if (dragging_) {
            dragging_ = false;
            refreshVisual();
            if (onReleased_) {
                onReleased_(value_);
            }
        }
    };
    listener->onTouchCancelled = [this](cocos2d::Touch*, cocos2d::Event*) {
        if (dragging_) {
            dragging_ = false;
            refreshVisual();
        }
    };
    cocos2d::Director::getInstance()->getEventDispatcher()->addEventListenerWithSceneGraphPriority(
        listener, this);

    refreshVisual();
    return true;
}

void SliderWidget::setValue(float value, bool notify) {
    value_ = clampUnit(value);
    refreshVisual();
    if (notify && onChanged_) {
        onChanged_(value_);
    }
}

void SliderWidget::setEnabled(bool enabled) {
    enabled_ = enabled;
    if (!enabled_) {
        dragging_ = false;
    }
    refreshVisual();
}

void SliderWidget::updateFromTouch(cocos2d::Touch* touch) {
    const cocos2d::Vec2 local = convertToNodeSpace(touch->getLocation());
    const float next = clampUnit(local.x / trackWidth_);
    value_ = next;
    refreshVisual();
    if (onChanged_) {
        onChanged_(value_);
    }
}

void SliderWidget::refreshVisual() {
    const float centerY = kControlHeight * 0.5f;
    const float knobX = trackWidth_ * value_;

    if (fillBar_ != nullptr) {
        fillBar_->setScaleX(value_);
        fillBar_->setColor(enabled_ ? cocos2d::Color3B(kAccent.r, kAccent.g, kAccent.b)
                                    : cocos2d::Color3B(110, 106, 118));
    }
    if (knobBorder_ != nullptr) {
        knobBorder_->setPosition(cocos2d::Vec2(knobX, centerY));
        knobBorder_->setColor(dragging_ ? cocos2d::Color3B(kAccent.r, kAccent.g, kAccent.b)
                                        : cocos2d::Color3B(kCardBorder.r, kCardBorder.g,
                                                           kCardBorder.b));
    }
    if (knobCore_ != nullptr) {
        knobCore_->setPosition(cocos2d::Vec2(knobX, centerY));
        knobCore_->setColor(enabled_ ? cocos2d::Color3B(kText.r, kText.g, kText.b)
                                     : cocos2d::Color3B(140, 136, 148));
        knobCore_->setScale(dragging_ ? 1.1f : 1.0f);
    }
}

}  // namespace sbireui
