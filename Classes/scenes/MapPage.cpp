#include "scenes/MapPage.h"

#include <algorithm>

#include "2d/CCClippingRectangleNode.h"
#include "ui/GameWidgets.h"

USING_NS_CC;

namespace {

constexpr float kViewportBottom = 144.0f;
constexpr float kViewportTop = 520.0f;
constexpr float kMapLeft = 150.0f;
constexpr float kMapWidth = 980.0f;
constexpr float kRowGap = 74.0f;
constexpr float kBaseY = 90.0f;

float nodeX(int column, int columns) {
    if (columns <= 1) {
        return kMapLeft + kMapWidth * 0.5f;
    }
    return kMapLeft + (static_cast<float>(column) / static_cast<float>(columns - 1)) * kMapWidth;
}

float nodeY(int row) {
    return kBaseY + static_cast<float>(row) * kRowGap;
}

cocos2d::LayerColor* makeBar(float width, float height, const cocos2d::Color4B& color) {
    auto* bar = cocos2d::LayerColor::create(color, width, height);
    bar->setIgnoreAnchorPointForPosition(false);
    bar->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    return bar;
}

}  // namespace

void MapPage::render(const sbire::play::GameView& v, bool enabled, std::function<void(int)> vote) {
    const auto& options = v.available;
    int lastRow = 0;
    for (const auto& node : v.map) lastRow = std::max(lastRow, node.row);
    const int columns = v.columns;
    const float viewportHeight = kViewportTop - kViewportBottom;
    const float contentHeight = kBaseY + lastRow * kRowGap + 50.0f;
    maxScroll_ = std::max(0.0f, contentHeight - viewportHeight);

    // 轻透视暗底框，让《自由引导奶蛙》背景隐约可见，同时保持路线清晰锐利。
    auto* mapBackdrop = makeBar(1160.0f, viewportHeight, Color4B(18, 14, 30, 148));
    mapBackdrop->setPosition(Vec2(60.0f, kViewportBottom));
    addChild(mapBackdrop, -1);

    auto* topBorder = makeBar(1160.0f, 2.0f, Color4B(255, 222, 68, 125));
    topBorder->setPosition(Vec2(60.0f, kViewportTop));
    addChild(topBorder, 2);

    auto* bottomBorder = makeBar(1160.0f, 2.0f, Color4B(132, 112, 168, 130));
    bottomBorder->setPosition(Vec2(60.0f, kViewportBottom));
    addChild(bottomBorder, 2);

    // 使用 ClippingRectangleNode 裁剪滚动地图，不再用实心黑条遮挡精美背景图。
    auto* viewport =
        ClippingRectangleNode::create(Rect(0.0f, kViewportBottom, sbireui::kWidth, viewportHeight));
    addChild(viewport, 0);

    mapLayer_ = Node::create();
    viewport->addChild(mapLayer_, 0);

    int focusRow = 0;
    if (v.node >= 0) {
        focusRow = v.map[v.node].row;
    }
    scrollOffset_ =
        std::min(maxScroll_, std::max(0.0f, focusRow * kRowGap - viewportHeight * 0.40f));

    auto* lines = DrawNode::create();
    lines->setPosition(Vec2::ZERO);
    mapLayer_->addChild(lines, -1);

    for (int row = 0; row <= lastRow; ++row) {
        const float y = nodeY(row);
        lines->drawLine(Vec2(kMapLeft - 20.0f, y), Vec2(kMapLeft + kMapWidth + 20.0f, y),
                        Color4F(0.65f, 0.58f, 0.78f, 0.20f));
    }

    for (const auto& node : v.map) {
        for (int nextId : node.next) {
            const auto& next = v.map[nextId];
            lines->drawLine(Vec2(nodeX(node.column, columns), nodeY(node.row)),
                            Vec2(nodeX(next.column, columns), nodeY(next.row)),
                            node.id == v.node              ? Color4F(sbireui::kAccent)
                            : node.visited && next.visited ? Color4F(sbireui::kBlock)
                                                           : Color4F(0.70f, 0.62f, 0.84f, 0.78f));
        }
    }

    using namespace sbireui;
    using namespace sbireui::widgets;
    for (const auto& node : v.map) {
        const bool available = std::find(options.begin(), options.end(), node.id) != options.end();
        const bool current = v.node == node.id;

        const bool selected = v.me().ready && node.id == v.selection;
        std::string text = (current        ? "[当前] "
                            : selected     ? "已投 "
                            : node.visited ? "[已过] "
                                           : "") +
                           sbire::RunMap::nodeTypeName(node.type);
        if (v.team())
            text += " " + std::to_string(node.id);
        const auto x = nodeX(node.column, columns);
        const auto y = nodeY(node.row);
        if (available && enabled) {
            button(
                mapLayer_, x, y, 136, text,
                [this, vote, y, id = node.id] {
                    const float screenY = kViewportBottom - scrollOffset_ + y;
                    if (screenY >= kViewportBottom && screenY <= kViewportTop)
                        vote(id);
                },
                kAccent, 40, 17);
            continue;
        }
        const auto border = current        ? kAccent
                            : selected     ? kHeal
                            : node.visited ? kBlock
                                           : kCardBorder;
        const auto color =
            node.type == sbire::NodeType::Rest                                          ? kHeal
            : node.type == sbire::NodeType::Elite || node.type == sbire::NodeType::Boss ? kDanger
            : node.type == sbire::NodeType::Treasure                                    ? kAccent
                                                                                        : kText;
        panel(mapLayer_, x, y, 126, 34, border);
        panel(mapLayer_, x, y, 122, 30, Color4B(28, 22, 44, 232));
        line(mapLayer_, x, y, text, 15, current || selected ? border : color, 116);
    }

    auto* track = makeBar(6.0f, viewportHeight, Color4B(54, 48, 64, 220));
    track->setPosition(Vec2(1238.0f, kViewportBottom));
    addChild(track, 5);

    const float thumbHeight = std::max(36.0f, viewportHeight * viewportHeight / contentHeight);
    scrollThumb_ = makeBar(8.0f, thumbHeight, sbireui::kAccent);
    scrollThumb_->setPosition(Vec2(1237.0f, kViewportBottom));
    addChild(scrollThumb_, 6);

    updateScrollPosition();

    auto* mouseListener_ = EventListenerMouse::create();
    mouseListener_->onMouseScroll = [this](EventMouse* event) {
        if (event == nullptr) {
            return;
        }
        scrollOffset_ -= event->getScrollY() * 48.0f;
        scrollOffset_ = std::min(maxScroll_, std::max(0.0f, scrollOffset_));
        updateScrollPosition();
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(mouseListener_, this);
}

void MapPage::updateScrollPosition() {
    if (mapLayer_ != nullptr) {
        mapLayer_->setPositionY(kViewportBottom - scrollOffset_);
    }
    if (scrollThumb_ != nullptr) {
        const float viewportHeight = kViewportTop - kViewportBottom;
        const float thumbHeight = scrollThumb_->getContentSize().height;
        const float travel = std::max(0.0f, viewportHeight - thumbHeight);
        const float t = maxScroll_ > 0.0f ? scrollOffset_ / maxScroll_ : 0.0f;
        scrollThumb_->setPositionY(kViewportBottom + t * travel);
    }
}
