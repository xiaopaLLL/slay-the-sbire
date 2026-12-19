// =============================================================================
// 文件：Classes/ui/CardWidget.cpp
// 职责：手牌卡牌控件实现。
// 说明：绘制费用/名称/类型/描述，处理触摸点击和选中高亮。
// 调用关系：被 BattleScene 和 RewardScene 创建；点击回调驱动选牌/奖励选择。
// =============================================================================

#include "ui/CardWidget.h"

#include <new>
#include <string>
#include <utility>

#include "core/Card.h"
#include "services/ResourcePackManager.h"
#include "ui/Theme.h"

namespace sbireui {
namespace {

constexpr float kCardWidth = 118.0f;
constexpr float kCardHeight = 168.0f;
constexpr float kArtWidth = 104.0f;
constexpr float kArtHeight = 60.0f;
constexpr float kArtX = (kCardWidth - kArtWidth) / 2.0f;
constexpr float kArtY = 74.0f;

cocos2d::Color4B cardColor(sbire::CardType type, bool playable) {
    if (!playable) {
        return cocos2d::Color4B(58, 54, 64, 255);
    }
    switch (type) {
        case sbire::CardType::Attack:
            return cocos2d::Color4B(142, 62, 62, 255);
        case sbire::CardType::Skill:
            return cocos2d::Color4B(52, 92, 138, 255);
        case sbire::CardType::Power:
            return cocos2d::Color4B(108, 70, 148, 255);
    }
    return kPanel;
}

// 按插画框宽高比居中裁切并等比缩放，避免任意尺寸原图变形或溢出。
void fitSpriteToBox(cocos2d::Sprite* sprite, float boxWidth, float boxHeight) {
    if (sprite == nullptr) {
        return;
    }
    const cocos2d::Size rawSize = sprite->getContentSize();
    if (rawSize.width <= 0.0f || rawSize.height <= 0.0f) {
        return;
    }

    const float targetAspect = boxWidth / boxHeight;
    const float rawAspect = rawSize.width / rawSize.height;
    float cropX = 0.0f;
    float cropY = 0.0f;
    float cropW = rawSize.width;
    float cropH = rawSize.height;

    if (rawAspect > targetAspect) {
        cropW = rawSize.height * targetAspect;
        cropX = (rawSize.width - cropW) * 0.5f;
    } else if (rawAspect < targetAspect) {
        cropH = rawSize.width / targetAspect;
        cropY = (rawSize.height - cropH) * 0.5f;
    }

    sprite->setTextureRect(cocos2d::Rect(cropX, cropY, cropW, cropH));
    sprite->setScaleX(boxWidth / cropW);
    sprite->setScaleY(boxHeight / cropH);
}

}  // namespace

// 手牌控件工厂：创建费用/名称/类型/描述和触摸监听。
CardWidget* CardWidget::create(const sbire::Card& card, bool playable, Callback onClick) {
    auto* widget = new (std::nothrow) CardWidget();
    if (widget && widget->initWith(card, playable, std::move(onClick))) {
        widget->autorelease();
        return widget;
    }
    CC_SAFE_DELETE(widget);
    return nullptr;
}

bool CardWidget::initWith(const sbire::Card& card, bool playable, Callback onClick) {
    if (!cocos2d::Node::init()) {
        return false;
    }

    cardType_ = card.type();
    playable_ = playable;
    onClick_ = std::move(onClick);
    setContentSize(cocos2d::Size(kCardWidth, kCardHeight));
    setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
    setCascadeOpacityEnabled(true);

    border_ = cocos2d::LayerColor::create(kCardBorder, kCardWidth + 6.0f, kCardHeight + 6.0f);
    border_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    border_->setPosition(cocos2d::Vec2(-3.0f, -3.0f));
    addChild(border_);

    background_ =
        cocos2d::LayerColor::create(cardColor(cardType_, playable), kCardWidth, kCardHeight);
    background_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    addChild(background_);

    // 顶部栏：左侧能量费用 + 右侧卡牌名称。
    auto* costBadge = cocos2d::LayerColor::create(cocos2d::Color4B(18, 16, 22, 235), 24.0f, 24.0f);
    costBadge->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    costBadge->setPosition(cocos2d::Vec2(4.0f, kCardHeight - 28.0f));
    addChild(costBadge);

    auto* costLabel = makeLabel(std::to_string(card.cost()), 15, kAccent);
    costLabel->setPosition(cocos2d::Vec2(16.0f, kCardHeight - 16.0f));
    addChild(costLabel);

    nameLabel_ = makeLabel(card.name(), 13, playable ? kText : kMuted);
    nameLabel_->setWidth(kCardWidth - 34.0f);
    nameLabel_->setAlignment(cocos2d::TextHAlignment::CENTER);
    nameLabel_->setPosition(cocos2d::Vec2(72.0f, kCardHeight - 16.0f));
    addChild(nameLabel_);

    // 中部插画框：暗色外框 + 卡牌插画（缺失时退回纯色占位）。
    auto* artBorder =
        cocos2d::LayerColor::create(cocos2d::Color4B(20, 18, 26, 255), kArtWidth + 4.0f,
                                    kArtHeight + 4.0f);
    artBorder->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    artBorder->setPosition(cocos2d::Vec2(kArtX - 2.0f, kArtY - 2.0f));
    addChild(artBorder);

    auto* artBackdrop =
        cocos2d::LayerColor::create(cocos2d::Color4B(32, 28, 40, 255), kArtWidth, kArtHeight);
    artBackdrop->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    artBackdrop->setPosition(cocos2d::Vec2(kArtX, kArtY));
    addChild(artBackdrop);

    const std::string resolvedImage = ResourcePackManager::instance().resolveCardImage(card);
    if (!resolvedImage.empty()) {
        artworkSprite_ = cocos2d::Sprite::create(resolvedImage);
    }
    if (artworkSprite_ != nullptr) {
        fitSpriteToBox(artworkSprite_, kArtWidth, kArtHeight);
        artworkSprite_->setPosition(
            cocos2d::Vec2(kArtX + kArtWidth * 0.5f, kArtY + kArtHeight * 0.5f));
        if (!playable) {
            artworkSprite_->setColor(cocos2d::Color3B(135, 130, 145));
        }
        addChild(artworkSprite_);
    } else {
        auto* placeholder = makeLabel(card.typeName(), 12, kMuted);
        placeholder->setPosition(
            cocos2d::Vec2(kArtX + kArtWidth * 0.5f, kArtY + kArtHeight * 0.5f));
        addChild(placeholder);
    }

    // 插画框下方类型标签条。
    auto* typeStrip =
        cocos2d::LayerColor::create(cocos2d::Color4B(24, 20, 32, 220), 46.0f, 15.0f);
    typeStrip->setIgnoreAnchorPointForPosition(false);
    typeStrip->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
    typeStrip->setPosition(cocos2d::Vec2(kCardWidth * 0.5f, 64.0f));
    addChild(typeStrip);

    auto* typeLabel = makeLabel(card.typeName(), 10, kMuted);
    typeLabel->setPosition(cocos2d::Vec2(kCardWidth * 0.5f, 64.0f));
    addChild(typeLabel);

    // 底部效果说明框（深色底板保证文字清晰）。
    auto* descBox =
        cocos2d::LayerColor::create(cocos2d::Color4B(18, 16, 24, 195), kCardWidth - 12.0f, 48.0f);
    descBox->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    descBox->setPosition(cocos2d::Vec2(6.0f, 6.0f));
    addChild(descBox);

    descriptionLabel_ = makeLabel(card.description(), 11, playable ? kText : kMuted);
    descriptionLabel_->setWidth(kCardWidth - 20.0f);
    descriptionLabel_->setAlignment(cocos2d::TextHAlignment::LEFT);
    descriptionLabel_->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
    descriptionLabel_->setPosition(cocos2d::Vec2(10.0f, 51.0f));
    addChild(descriptionLabel_);

    disabledOverlay_ =
        cocos2d::LayerColor::create(cocos2d::Color4B(10, 8, 14, 90), kCardWidth, kCardHeight);
    disabledOverlay_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    disabledOverlay_->setVisible(!playable);
    addChild(disabledOverlay_);

    auto* listener = cocos2d::EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = [this](cocos2d::Touch* touch, cocos2d::Event*) {
        if (!onClick_ || !playable_ || getParent() == nullptr) {
            return false;
        }
        const cocos2d::Vec2 local = getParent()->convertToNodeSpace(touch->getLocation());
        if (getBoundingBox().containsPoint(local)) {
            pressed_ = true;
            refreshVisual();
            return true;
        }
        return false;
    };
    listener->onTouchEnded = [this](cocos2d::Touch*, cocos2d::Event*) {
        pressed_ = false;
        refreshVisual();
        if (onClick_) {
            onClick_();
        }
    };
    listener->onTouchCancelled = [this](cocos2d::Touch*, cocos2d::Event*) {
        pressed_ = false;
        refreshVisual();
    };
    cocos2d::Director::getInstance()->getEventDispatcher()->addEventListenerWithSceneGraphPriority(
        listener, this);

    return true;
}

// 选中时放大并高亮边框；BattleScene 用它表示当前选牌。
void CardWidget::setSelected(bool selected) {
    if (selected_ == selected) {
        return;
    }
    selected_ = selected;
    refreshVisual();
}

void CardWidget::setPlayable(bool playable) {
    if (playable_ == playable) {
        return;
    }
    playable_ = playable;
    refreshPlayableVisual();
}

void CardWidget::setOnClick(Callback onClick) {
    onClick_ = std::move(onClick);
}

void CardWidget::refreshPlayableVisual() {
    const cocos2d::Color4B bg = cardColor(cardType_, playable_);
    if (background_ != nullptr) {
        background_->setColor(cocos2d::Color3B(bg.r, bg.g, bg.b));
    }
    if (artworkSprite_ != nullptr) {
        artworkSprite_->setColor(playable_ ? cocos2d::Color3B::WHITE
                                           : cocos2d::Color3B(135, 130, 145));
    }
    if (nameLabel_ != nullptr) {
        const auto targetColor = playable_ ? kText : kMuted;
        if (nameLabel_->getTextColor() != targetColor) {
            nameLabel_->setTextColor(targetColor);
        }
    }
    if (descriptionLabel_ != nullptr) {
        const auto targetColor = playable_ ? kText : kMuted;
        if (descriptionLabel_->getTextColor() != targetColor) {
            descriptionLabel_->setTextColor(targetColor);
        }
    }
    if (disabledOverlay_ != nullptr) {
        disabledOverlay_->setVisible(!playable_);
    }
}

void CardWidget::refreshVisual() {
    const bool highlighted = selected_ || pressed_;
    if (highlighted) {
        setScale(1.06f);
        if (border_ != nullptr) {
            border_->setColor(cocos2d::Color3B(kAccent.r, kAccent.g, kAccent.b));
        }
    } else {
        setScale(1.0f);
        if (border_ != nullptr) {
            border_->setColor(cocos2d::Color3B(kCardBorder.r, kCardBorder.g, kCardBorder.b));
        }
    }
}

}  // namespace sbireui
