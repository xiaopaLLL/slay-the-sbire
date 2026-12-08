#include "ui/CardWidget.h"

#include <new>
#include <string>
#include <utility>

#include "core/Card.h"
#include "ui/Theme.h"

namespace emberui {
namespace {

constexpr float kCardWidth = 118.0f;
constexpr float kCardHeight = 164.0f;

cocos2d::Color4B cardColor(ember::CardType type, bool playable) {
    if (!playable) {
        return cocos2d::Color4B(58, 54, 64, 255);
    }
    switch (type) {
        case ember::CardType::Attack:
            return cocos2d::Color4B(142, 62, 62, 255);
        case ember::CardType::Skill:
            return cocos2d::Color4B(52, 92, 138, 255);
        case ember::CardType::Power:
            return cocos2d::Color4B(108, 70, 148, 255);
    }
    return kPanel;
}

}  // namespace

CardWidget* CardWidget::create(const ember::Card& card, bool playable, Callback onClick) {
    auto* widget = new (std::nothrow) CardWidget();
    if (widget && widget->initWith(card, playable, std::move(onClick))) {
        widget->autorelease();
        return widget;
    }
    CC_SAFE_DELETE(widget);
    return nullptr;
}

bool CardWidget::initWith(const ember::Card& card, bool playable, Callback onClick) {
    if (!cocos2d::Node::init()) {
        return false;
    }

    playable_ = playable;
    onClick_ = std::move(onClick);
    setContentSize(cocos2d::Size(kCardWidth, kCardHeight));
    setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));

    border_ = cocos2d::LayerColor::create(kCardBorder, kCardWidth + 6.0f, kCardHeight + 6.0f);
    border_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    border_->setPosition(cocos2d::Vec2(-3.0f, -3.0f));
    addChild(border_);

    auto* background = cocos2d::LayerColor::create(cardColor(card.type(), playable), kCardWidth,
                                                   kCardHeight);
    background->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    addChild(background);

    auto* costCircle = cocos2d::LayerColor::create(cocos2d::Color4B(18, 16, 22, 230), 28.0f, 28.0f);
    costCircle->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    costCircle->setPosition(cocos2d::Vec2(4.0f, kCardHeight - 32.0f));
    addChild(costCircle);

    auto* costLabel = makeLabel(std::to_string(card.cost()), 18, kAccent);
    costLabel->setPosition(cocos2d::Vec2(18.0f, kCardHeight - 18.0f));
    addChild(costLabel);

    auto* nameLabel = makeLabel(card.name(), 16, playable ? kText : kMuted);
    nameLabel->setWidth(kCardWidth - 12.0f);
    nameLabel->setAlignment(cocos2d::TextHAlignment::CENTER);
    nameLabel->setPosition(cocos2d::Vec2(kCardWidth / 2.0f, kCardHeight - 52.0f));
    addChild(nameLabel);

    auto* typeLabel = makeLabel(card.typeName(), 11, kMuted);
    typeLabel->setPosition(cocos2d::Vec2(kCardWidth / 2.0f, kCardHeight - 76.0f));
    addChild(typeLabel);

    auto* descriptionLabel = makeLabel(card.description(), 13, playable ? kText : kMuted);
    descriptionLabel->setWidth(kCardWidth - 16.0f);
    descriptionLabel->setAlignment(cocos2d::TextHAlignment::LEFT);
    descriptionLabel->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
    descriptionLabel->setPosition(cocos2d::Vec2(8.0f, kCardHeight - 88.0f));
    addChild(descriptionLabel);

    if (!playable) {
        auto* overlay = cocos2d::LayerColor::create(cocos2d::Color4B(10, 8, 14, 90), kCardWidth,
                                                    kCardHeight);
        overlay->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
        addChild(overlay);
    }

    auto* listener = cocos2d::EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = [this](cocos2d::Touch* touch, cocos2d::Event*) {
        if (!playable_ || getParent() == nullptr) {
            return false;
        }
        const cocos2d::Vec2 local = getParent()->convertToNodeSpace(touch->getLocation());
        if (getBoundingBox().containsPoint(local)) {
            setSelected(true);
            return true;
        }
        return false;
    };
    listener->onTouchEnded = [this](cocos2d::Touch*, cocos2d::Event*) {
        setSelected(false);
        if (onClick_) {
            onClick_();
        }
    };
    listener->onTouchCancelled = [this](cocos2d::Touch*, cocos2d::Event*) { setSelected(false); };
    cocos2d::Director::getInstance()->getEventDispatcher()->addEventListenerWithSceneGraphPriority(
        listener, this);

    return true;
}

void CardWidget::setSelected(bool selected) {
    selected_ = selected;
    refreshVisual();
}

void CardWidget::refreshVisual() {
    if (selected_) {
        setScale(1.06f);
        if (border_ != nullptr) {
            border_->setColor(cocos2d::Color3B(kAccent.r, kAccent.g, kAccent.b));
        }
    } else {
        setScale(1.0f);
        if (border_ != nullptr) {
            border_->setColor(
                cocos2d::Color3B(kCardBorder.r, kCardBorder.g, kCardBorder.b));
        }
    }
}

}  // namespace emberui
