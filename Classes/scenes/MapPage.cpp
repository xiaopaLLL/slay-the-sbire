#include "scenes/MapPage.h"

#include <algorithm>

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
    // 可视区域由上下两块遮罩限定。遮罩只负责显示，点击范围另由 节点回调 判断。
    const float viewportHeight = kViewportTop - kViewportBottom;
    const float contentHeight = kBaseY + lastRow * kRowGap + 50.0f;
    maxScroll_ = std::max(0.0f, contentHeight - viewportHeight);

    // 地图层直接挂在场景上；顶部/底部用不透明遮罩挡住滚动出界的节点。
    mapLayer_ = Node::create();
    addChild(mapLayer_, 0);

    // 初始滚动位置：第一次进入看底部起点；从已走过节点返回时，聚焦当前节点。
    int focusRow = 0;
    if (v.node >= 0) {
        focusRow = v.map[v.node].row;
    }
    scrollOffset_ =
        std::min(maxScroll_, std::max(0.0f, focusRow * kRowGap - viewportHeight * 0.40f));

    // 先画连线，再放节点按钮。
    auto* lines = DrawNode::create();
    lines->setPosition(Vec2::ZERO);
    mapLayer_->addChild(lines, -1);

    for (int row = 0; row <= lastRow; ++row) {
        const float y = nodeY(row);
        lines->drawLine(Vec2(kMapLeft - 20.0f, y), Vec2(kMapLeft + kMapWidth + 20.0f, y),
                        Color4F(0.45f, 0.42f, 0.52f, 0.18f));
    }

    for (const auto& node : v.map) {
        for (int nextId : node.next) {
            const auto& next = v.map[nextId];
            lines->drawLine(Vec2(nodeX(node.column, columns), nodeY(node.row)),
                            Vec2(nodeX(next.column, columns), nodeY(next.row)),
                            node.id == v.node              ? Color4F(sbireui::kAccent)
                            : node.visited && next.visited ? Color4F(sbireui::kBlock)
                                                           : Color4F(sbireui::kCardBorder));
        }
    }

    using namespace sbireui;
    using namespace sbireui::widgets;
    for (const auto& node : v.map) {
        const bool available = std::find(options.begin(), options.end(), node.id) != options.end();
        const bool current = v.node == node.id;

        const bool selected = v.me().ready && node.id == v.selection;
        std::string text = (current        ? "◆ "
                            : selected     ? "已投 "
                            : node.visited ? "✓ "
                                           : "") +
                           sbire::RunMap::nodeTypeName(node.type);
        if (v.team())
            text += " " + std::to_string(node.id);
        const auto x = nodeX(node.column, columns);
        const auto y = nodeY(node.row);
        if (available && enabled) {
            button(
                mapLayer_, x, y, 132, text,
                [this, vote, y, id = node.id] {
                    const float screenY = kViewportBottom - scrollOffset_ + y;
                    if (screenY >= kViewportBottom && screenY <= kViewportTop)
                        vote(id);
                },
                kAccent, 40, 18);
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
        panel(mapLayer_, x, y, 124, 34, border);
        panel(mapLayer_, x, y, 121, 31, kPanel);
        line(mapLayer_, x, y, text, 16, current || selected ? border : color, 115);
    }

    // 滚动条轨道 + 滑块（固定在窗口右侧，不随地图移动）。
    auto* track = makeBar(6.0f, viewportHeight, Color4B(54, 48, 64, 220));
    track->setPosition(Vec2(1238.0f, kViewportBottom));
    addChild(track, 5);

    const float thumbHeight = std::max(36.0f, viewportHeight * viewportHeight / contentHeight);
    scrollThumb_ = makeBar(8.0f, thumbHeight, sbireui::kAccent);
    scrollThumb_->setPosition(Vec2(1237.0f, kViewportBottom));
    addChild(scrollThumb_, 6);

    // 遮住滚动到顶部/底部之外的节点，形成固定可视窗口。
    auto* headerMask =
        makeBar(sbireui::kWidth, sbireui::kHeight - kViewportTop, sbireui::kBackground);
    headerMask->setPosition(Vec2(0.0f, kViewportTop));
    addChild(headerMask, 9);

    auto* footerMask = makeBar(sbireui::kWidth, kViewportBottom, sbireui::kBackground);
    footerMask->setPosition(Vec2(0.0f, 0.0f));
    addChild(footerMask, 9);

    updateScrollPosition();

    // 鼠标滚轮：向上滚看更高层，向下滚回起点。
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
        // 偏移量为 0 时显示底部起点。偏移越大，地图层向下移动，露出更高的行。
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
