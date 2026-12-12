#include "ui/CheckBoxWidget.h"

#include <new>
#include <utility>

#include "ui/Theme.h"

namespace sbireui {
namespace {

constexpr float kBoxSize = 22.0f;
constexpr float kControlHeight = 30.0f;
constexpr float kLabelGap = 12.0f;

}  // namespace

CheckBoxWidget* CheckBoxWidget::create(const std::string& label, bool checked, Callback onToggled) {
    auto* widget = new (std::nothrow) CheckBoxWidget();
    if (widget && widget->initWith(label, checked, std::move(onToggled))) {
        widget->autorelease();
        return widget;
    }
    CC_SAFE_DELETE(widget);
    return nullptr;
}

bool CheckBoxWidget::initWith(const std::string& label, bool checked, Callback onToggled) {
    if (!cocos2d::Node::init()) {
        return false;
    }

    checked_ = checked;
    onToggled_ = std::move(onToggled);

    setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));

    const float boxY = (kControlHeight - kBoxSize) * 0.5f;

    boxBorder_ = cocos2d::LayerColor::create(kCardBorder, kBoxSize + 4.0f, kBoxSize + 4.0f);
    boxBorder_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    boxBorder_->setPosition(cocos2d::Vec2(-2.0f, boxY - 2.0f));
    addChild(boxBorder_);

    boxFill_ = cocos2d::LayerColor::create(cocos2d::Color4B(20, 18, 28, 255), kBoxSize, kBoxSize);
    boxFill_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    boxFill_->setPosition(cocos2d::Vec2(0.0f, boxY));
    addChild(boxFill_);

    checkMark_ = cocos2d::DrawNode::create();
    const cocos2d::Color4F markColor(kAccent.r / 255.0f, kAccent.g / 255.0f, kAccent.b / 255.0f,
                                     1.0f);
    checkMark_->drawSegment(cocos2d::Vec2(4.0f, boxY + 11.0f), cocos2d::Vec2(9.0f, boxY + 5.5f),
                            2.0f, markColor);
    checkMark_->drawSegment(cocos2d::Vec2(9.0f, boxY + 5.5f), cocos2d::Vec2(18.0f, boxY + 16.5f),
                            2.0f, markColor);
    addChild(checkMark_);

    label_ = makeLabel(label, 17, kText);
    label_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
    label_->setPosition(cocos2d::Vec2(kBoxSize + kLabelGap, kControlHeight * 0.5f));
    addChild(label_);

    const float totalWidth = kBoxSize + kLabelGap + label_->getContentSize().width;
    setContentSize(cocos2d::Size(totalWidth, kControlHeight));

    auto* listener = cocos2d::EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = [this](cocos2d::Touch* touch, cocos2d::Event*) {
        if (!isVisible()) {
            return false;
        }
        const cocos2d::Vec2 local = convertToNodeSpace(touch->getLocation());
        const cocos2d::Size size = getContentSize();
        return local.x >= -4.0f && local.x <= size.width + 8.0f && local.y >= 0.0f &&
               local.y <= size.height;
    };
    listener->onTouchEnded = [this](cocos2d::Touch* touch, cocos2d::Event*) {
        const cocos2d::Vec2 local = convertToNodeSpace(touch->getLocation());
        const cocos2d::Size size = getContentSize();
        if (local.x >= -8.0f && local.x <= size.width + 12.0f && local.y >= -6.0f &&
            local.y <= size.height + 6.0f) {
            setChecked(!checked_, true);
        }
    };
    cocos2d::Director::getInstance()->getEventDispatcher()->addEventListenerWithSceneGraphPriority(
        listener, this);

    refreshVisual();
    return true;
}

void CheckBoxWidget::setChecked(bool checked, bool notify) {
    checked_ = checked;
    refreshVisual();
    if (notify && onToggled_) {
        onToggled_(checked_);
    }
}

void CheckBoxWidget::refreshVisual() {
    if (boxBorder_ != nullptr) {
        boxBorder_->setColor(checked_ ? cocos2d::Color3B(kAccent.r, kAccent.g, kAccent.b)
                                      : cocos2d::Color3B(kCardBorder.r, kCardBorder.g,
                                                         kCardBorder.b));
    }
    if (checkMark_ != nullptr) {
        checkMark_->setVisible(checked_);
    }
}

}  // namespace sbireui
