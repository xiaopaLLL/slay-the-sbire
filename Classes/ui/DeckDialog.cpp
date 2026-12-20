#include "ui/DeckDialog.h"

#include <algorithm>
#include <map>
#include <new>
#include <string>
#include <utility>
#include <vector>

#include "core/Card.h"
#include "data/CardLibrary.h"
#include "ui/CardWidget.h"
#include "ui/Theme.h"

namespace sbireui {
using namespace cocos2d;

namespace {

constexpr float kViewportBottom = 100.0f;
constexpr float kViewportTop = 590.0f;
constexpr float kViewportHeight = kViewportTop - kViewportBottom;
constexpr float kColumns = 6.0f;
constexpr float kCardSpacingX = 140.0f;
constexpr float kCardSpacingY = 210.0f;
constexpr float kStartX = 231.0f;

LayerColor* makeBar(float width, float height, const Color4B& color) {
    auto* bar = LayerColor::create(color, width, height);
    bar->setIgnoreAnchorPointForPosition(false);
    bar->setAnchorPoint(Vec2(0.0f, 0.0f));
    return bar;
}

}  // namespace

DeckDialog* DeckDialog::create(const std::vector<std::string>& cardIds, CloseCallback onClose) {
    auto* dialog = new (std::nothrow) DeckDialog();
    if (dialog && dialog->initWith(cardIds, std::move(onClose))) {
        dialog->autorelease();
        return dialog;
    }
    CC_SAFE_DELETE(dialog);
    return nullptr;
}

bool DeckDialog::initWith(const std::vector<std::string>& cardIds, CloseCallback onClose) {
    if (!Node::init()) {
        return false;
    }
    onClose_ = std::move(onClose);
    setContentSize(Size(kWidth, kHeight));

    // 半透明背景：保留下层战斗/地图场景的可见性。
    auto* backdrop = LayerColor::create(Color4B(8, 6, 12, 190), kWidth, kHeight);
    backdrop->setIgnoreAnchorPointForPosition(false);
    backdrop->setAnchorPoint(Vec2(0.0f, 0.0f));
    addChild(backdrop, 0);

    auto* border = makeBar(1106.0f, 626.0f, kCardBorder);
    border->setPosition(Vec2(87.0f, 47.0f));
    addChild(border, 1);

    auto* panel = makeBar(1100.0f, 620.0f, kPanel);
    panel->setPosition(Vec2(90.0f, 50.0f));
    addChild(panel, 2);

    auto* header = makeBar(1100.0f, 80.0f, kPanelLight);
    header->setPosition(Vec2(90.0f, kViewportTop));
    addChild(header, 4);

    auto* footer = makeBar(1100.0f, 50.0f, kPanel);
    footer->setPosition(Vec2(90.0f, 50.0f));
    addChild(footer, 4);

    auto* title = makeLabel("当前牌组 · " + std::to_string(cardIds.size()) + " 张", 26, kAccent);
    title->setPosition(Vec2(130.0f, 632.0f));
    title->setAnchorPoint(Vec2(0.0f, 0.5f));
    addChild(title, 6);

    auto* closeItem = makeButton("×", 30, [this](Ref*) { close(); }, kMuted);
    closeItem->setPosition(Vec2(1146.0f, 632.0f));
    auto* closeMenu = Menu::create(closeItem, nullptr);
    closeMenu->setPosition(Vec2::ZERO);
    addChild(closeMenu, 7);

    auto* hint = makeLabel("滚轮上下浏览 · ESC 关闭", 14, kMuted);
    hint->setPosition(Vec2(640.0f, 75.0f));
    addChild(hint, 6);

    content_ = Node::create();
    addChild(content_, 3);
    buildCards(cardIds);

    // 滚动条。
    auto* track = makeBar(6.0f, kViewportHeight, Color4B(54, 48, 64, 220));
    track->setPosition(Vec2(1178.0f, kViewportBottom));
    addChild(track, 5);
    const float thumbHeight = std::max(36.0f, kViewportHeight * kViewportHeight /
                                                 std::max(1.0f, kViewportHeight + maxScroll_));
    scrollThumb_ = makeBar(8.0f, thumbHeight, kAccent);
    scrollThumb_->setPosition(Vec2(1177.0f, kViewportBottom));
    addChild(scrollThumb_, 6);

    updateScroll();

    // 背景吞掉点击，避免点到下层战斗/地图。
    touchListener_ = EventListenerTouchOneByOne::create();
    touchListener_->setSwallowTouches(true);
    touchListener_->onTouchBegan = [](Touch*, Event*) { return true; };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(touchListener_, backdrop);

    // 滚轮只滚动牌组内容，不滚下层地图。
    mouseListener_ = EventListenerMouse::create();
    mouseListener_->onMouseScroll = [this](EventMouse* event) {
        if (event == nullptr || closing_) {
            return;
        }
        scrollOffset_ += event->getScrollY() * 48.0f;
        scrollOffset_ = std::min(maxScroll_, std::max(0.0f, scrollOffset_));
        updateScroll();
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(mouseListener_, this);

    keyListener_ = EventListenerKeyboard::create();
    keyListener_->onKeyReleased = [this](EventKeyboard::KeyCode code, Event*) {
        if (code == EventKeyboard::KeyCode::KEY_ESCAPE) {
            close();
        }
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(keyListener_, this);

    return true;
}

void DeckDialog::buildCards(const std::vector<std::string>& cardIds) {
    std::map<std::string, int> counts;
    std::vector<std::string> order;
    for (const auto& id : cardIds) {
        if (counts[id]++ == 0) {
            order.push_back(id);
        }
    }

    const int rows = static_cast<int>((order.size() + static_cast<std::size_t>(kColumns) - 1) /
                                      static_cast<std::size_t>(kColumns));
    const float contentHeight = rows * kCardSpacingY + 40.0f;
    maxScroll_ = std::max(0.0f, contentHeight - kViewportHeight);
    scrollOffset_ = maxScroll_;

    for (std::size_t i = 0; i < order.size(); ++i) {
        const auto card = sbire::CardLibrary::create(order[i]);
        if (!card) {
            continue;
        }
        const int row = static_cast<int>(i / static_cast<std::size_t>(kColumns));
        const int col = static_cast<int>(i % static_cast<std::size_t>(kColumns));
        const float x = kStartX + col * kCardSpacingX;
        const float y = contentHeight - 110.0f - row * kCardSpacingY;

        auto* widget = CardWidget::create(*card, true, nullptr);
        if (widget != nullptr) {
            widget->setPosition(Vec2(x, y));
            content_->addChild(widget);
        }

        auto* countLabel = makeLabel("×" + std::to_string(counts[order[i]]), 15, kAccent);
        countLabel->setPosition(Vec2(x + 38.0f, y - 102.0f));
        content_->addChild(countLabel, 2);
    }
}

void DeckDialog::updateScroll() {
    if (content_ != nullptr) {
        content_->setPositionY(kViewportBottom - scrollOffset_);
    }
    if (scrollThumb_ != nullptr) {
        const float thumbHeight = scrollThumb_->getContentSize().height;
        const float travel = std::max(0.0f, kViewportHeight - thumbHeight);
        const float t = maxScroll_ > 0.0f ? scrollOffset_ / maxScroll_ : 1.0f;
        scrollThumb_->setPositionY(kViewportBottom + t * travel);
    }
}

void DeckDialog::close() {
    if (closing_) {
        return;
    }
    closing_ = true;
    if (mouseListener_ != nullptr) {
        _eventDispatcher->removeEventListener(mouseListener_);
        mouseListener_ = nullptr;
    }
    if (keyListener_ != nullptr) {
        _eventDispatcher->removeEventListener(keyListener_);
        keyListener_ = nullptr;
    }
    if (touchListener_ != nullptr) {
        _eventDispatcher->removeEventListener(touchListener_);
        touchListener_ = nullptr;
    }
    removeFromParent();
    if (onClose_) {
        auto callback = std::move(onClose_);
        callback();
    }
}

void DeckDialog::onExit() {
    if (mouseListener_ != nullptr) {
        _eventDispatcher->removeEventListener(mouseListener_);
        mouseListener_ = nullptr;
    }
    if (keyListener_ != nullptr) {
        _eventDispatcher->removeEventListener(keyListener_);
        keyListener_ = nullptr;
    }
    if (touchListener_ != nullptr) {
        _eventDispatcher->removeEventListener(touchListener_);
        touchListener_ = nullptr;
    }
    Node::onExit();
}

}  // namespace sbireui
