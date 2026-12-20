// =============================================================================
// 文件：Classes/scenes/MapScene.cpp
// 职责：地图场景实现。
// 说明：绘制 StS 式分支节点和连线，并用可滚动窗口展示整层地图。
// 调用关系：使用 GameSession::map()/enterNode；切换 BattleScene/RestScene/TreasureScene。
// =============================================================================

#include "scenes/MapScene.h"

#include <algorithm>
#include <string>

#include "data/CharacterLibrary.h"
#include "data/RelicLibrary.h"
#include "run/GameSession.h"
#include "scenes/BattleScene.h"
#include "scenes/MainMenuScene.h"
#include "scenes/RestScene.h"
#include "scenes/TreasureScene.h"
#include "ui/DeckDialog.h"
#include "ui/Theme.h"

USING_NS_CC;

namespace {

constexpr float kViewportBottom = 100.0f;
constexpr float kViewportTop = 560.0f;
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

Scene* MapScene::createScene() {
    return MapScene::create();
}

// 地图 UI：顶部状态、可滚动节点/连线、滚动条、返回按钮。
bool MapScene::init() {
    if (!Scene::init()) {
        return false;
    }

    auto& session = sbire::GameSession::instance();
    const auto& run = session.run();
    const auto& map = session.map();

    sbireui::addBackground(this);//background也是这个mapscene的子节点，绘制顺序为-100，显示在其他节点后面

    // 顶部固定信息区：标题 / 角色状态 / 遗物 / 操作提示。
    auto* title = sbireui::makeLabel("第一层 · 灰烬回廊", 32, sbireui::kAccent);
    title->setPosition(Vec2(sbireui::kWidth / 2.0f, 678.0f));
    addChild(title, 10);

    const auto& character = sbire::characterDef(run.character());
    auto* status = sbireui::makeLabel(character.name + "   HP " + std::to_string(run.hp()) + "/" +
                                          std::to_string(run.maxHp()) + "   牌组 " +
                                          std::to_string(run.deck().size()) + " 张   遗物 " +
                                          std::to_string(run.relics().size()) + " 件",
                                      18, sbireui::kText);
    status->setPosition(Vec2(sbireui::kWidth / 2.0f, 640.0f));
    addChild(status, 10);

    std::string relicText = "遗物：";
    if (run.relics().empty()) {
        relicText += "无";
    }
    for (std::size_t i = 0; i < run.relics().size(); ++i) {
        if (i > 0) {
            relicText += "、";
        }
        relicText += sbire::relicName(run.relics()[i]);
    }
    auto* relics = sbireui::makeLabel(relicText, 15, sbireui::kBlock);
    relics->setPosition(Vec2(sbireui::kWidth / 2.0f, 612.0f));
    addChild(relics, 10);

    auto* hint = sbireui::makeLabel("滚轮 ↑↓ 浏览整层地图；点击高亮节点前进", 15, sbireui::kMuted);
    hint->setPosition(Vec2(sbireui::kWidth / 2.0f, 586.0f));
    addChild(hint, 10);

    // 可视区域由上下两块遮罩限定。遮罩只负责显示，点击范围另由 isNodeVisible() 判断。
    const float viewportHeight = kViewportTop - kViewportBottom;
    const float contentHeight = kBaseY + map.bossRow() * kRowGap + 50.0f;
    maxScroll_ = std::max(0.0f, contentHeight - viewportHeight);

    // 地图层直接挂在场景上；顶部/底部用不透明遮罩挡住滚动出界的节点。
    mapLayer_ = Node::create();
    addChild(mapLayer_, 0);

    // 初始滚动位置：第一次进入看底部起点；从已走过节点返回时，聚焦当前节点。
    int focusRow = 0;
    if (map.currentNode() >= 0) {
        focusRow = map.node(map.currentNode()).row;
    }
    scrollOffset_ = std::min(maxScroll_,
                             std::max(0.0f, focusRow * kRowGap - viewportHeight * 0.40f));

    // 先画连线，再放节点按钮。
    auto* lines = DrawNode::create();
    lines->setPosition(Vec2::ZERO);
    mapLayer_->addChild(lines, -1);

    for (int row = 0; row <= map.bossRow(); ++row) {
        const float y = nodeY(row);
        lines->drawLine(Vec2(kMapLeft - 20.0f, y), Vec2(kMapLeft + kMapWidth + 20.0f, y),
                        Color4F(0.45f, 0.42f, 0.52f, 0.18f));
    }

    for (const auto& node : map.nodes()) {
        for (int nextId : node.next) {
            const auto& next = map.node(nextId);
            lines->drawLine(Vec2(nodeX(node.column, map.columns()), nodeY(node.row)),
                            Vec2(nodeX(next.column, map.columns()), nodeY(next.row)),
                            Color4F(0.34f, 0.30f, 0.40f, 1.0f));
        }
    }

    const auto options = map.available();
    auto* mapMenu = Menu::create();
    mapMenu->setPosition(Vec2::ZERO);
    mapLayer_->addChild(mapMenu);

    for (const auto& node : map.nodes()) {
        const bool available = std::find(options.begin(), options.end(), node.id) != options.end();
        const bool current = map.currentNode() == node.id;

        std::string text;
        if (current) {
            text = "◆ " + sbire::RunMap::nodeTypeName(node.type);
        } else if (node.visited) {
            text = "✓ " + sbire::RunMap::nodeTypeName(node.type);
        } else if (available) {
            text = sbire::RunMap::nodeTypeName(node.type);
        } else {
            text = sbire::RunMap::nodeTypeName(node.type);
        }

        Color4B color = Color4B(96, 92, 104, 255);
        if (current) {
            color = sbireui::kText;
        } else if (node.visited) {
            color = sbireui::kMuted;
        } else if (available) {
            color = sbireui::kAccent;
        }

        auto* label =
            sbireui::makeLabel(text, node.type == sbire::NodeType::Boss ? 22 : 16, color);
        auto* item =
            MenuItemLabel::create(label, [this, id = node.id](Ref*) { onNodeClicked(id); });//点击节点时，调用MapScene::onNodeClicked()，传入节点id
        item->setPosition(Vec2(nodeX(node.column, map.columns()), nodeY(node.row)));
        item->setEnabled(available);
        mapMenu->addChild(item);
    }

    // 滚动条轨道 + 滑块（固定在窗口右侧，不随地图移动）。
    auto* track = makeBar(6.0f, viewportHeight, Color4B(54, 48, 64, 220));
    track->setPosition(Vec2(1238.0f, kViewportBottom));
    addChild(track, 5);

    const float thumbHeight = std::max(36.0f, viewportHeight * viewportHeight / contentHeight);
    scrollThumb_ = makeBar(8.0f, thumbHeight, sbireui::kAccent);
    scrollThumb_->setPosition(Vec2(1237.0f, kViewportBottom));
    addChild(scrollThumb_, 6);

    // 固定按钮区：返回主菜单不随地图滚动。
    auto* fixedMenu = Menu::create();
    fixedMenu->setPosition(Vec2::ZERO);
    addChild(fixedMenu, 10);

    auto* backItem = sbireui::makeButton("返回主菜单", 18, CC_CALLBACK_1(MapScene::onBack, this),
                                         sbireui::kMuted);
    backItem->setPosition(Vec2(100.0f, 34.0f));
    fixedMenu->addChild(backItem);

    auto* deckItem = sbireui::makeButton("牌组", 18, [this](Ref*) {
        if (deckOpen_) {
            return;
        }
        deckOpen_ = true;
        auto* dialog = sbireui::DeckDialog::create(
            sbire::GameSession::instance().run().deck(),
            [this]() { deckOpen_ = false; });
        addChild(dialog, 100);
    }, sbireui::kBlock);
    deckItem->setPosition(Vec2(200.0f, 34.0f));
    fixedMenu->addChild(deckItem);

    auto* progress = sbireui::makeLabel("分支路线：滚轮浏览，点击高亮节点前进", 14,
                                        sbireui::kMuted);
    progress->setPosition(Vec2(sbireui::kWidth - 210.0f, 34.0f));
    addChild(progress, 10);

    // 遮住滚动到顶部/底部之外的节点，形成固定可视窗口。
    auto* headerMask = makeBar(sbireui::kWidth, sbireui::kHeight - kViewportTop,
                               sbireui::kBackground);
    headerMask->setPosition(Vec2(0.0f, kViewportTop));
    addChild(headerMask, 9);

    auto* footerMask = makeBar(sbireui::kWidth, kViewportBottom, sbireui::kBackground);
    footerMask->setPosition(Vec2(0.0f, 0.0f));
    addChild(footerMask, 9);

    updateScrollPosition();

    // 鼠标滚轮：向上滚看更高层，向下滚回起点。
    mouseListener_ = EventListenerMouse::create();
    mouseListener_->onMouseScroll = [this](EventMouse* event) {
        if (event == nullptr || deckOpen_) {
            return;
        }
        scrollOffset_ -= event->getScrollY() * 48.0f;
        scrollOffset_ = std::min(maxScroll_, std::max(0.0f, scrollOffset_));
        updateScrollPosition();
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(mouseListener_, this);

    return true;
}

void MapScene::onExit() {
    if (mouseListener_ != nullptr) {
        _eventDispatcher->removeEventListener(mouseListener_);
        mouseListener_ = nullptr;
    }
    Scene::onExit();
}

void MapScene::updateScrollPosition() {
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

bool MapScene::isNodeVisible(int nodeId) const {
    const auto& map = sbire::GameSession::instance().map();
    const auto& node = map.node(nodeId);
    const float y = kViewportBottom - scrollOffset_ + nodeY(node.row);
    return y >= kViewportBottom - 12.0f && y <= kViewportTop + 12.0f;
}

// 节点点击：先确认节点在可视窗口内，再交给 GameSession 推进。
void MapScene::onNodeClicked(int nodeId) {
    if (!isNodeVisible(nodeId)) {
        return;
    }

    auto& session = sbire::GameSession::instance();
    // 只有会话准备好房间后才切场景。失败时保留原地图和可选路线。
    if (!session.enterNode(nodeId)) {//战斗分支时这一步enternode最后执行到beginplayerturn()，会把phase_改为BattlePhase::PlayerTurn，返回true
        return;
    }
    switch (session.phase()) {
        case sbire::RunPhase::Map:
            // 起点只是入口：进入后重新加载地图，展示第一层可选分支。
            Director::getInstance()->replaceScene(MapScene::createScene());
            break;
        case sbire::RunPhase::Battle:
            Director::getInstance()->replaceScene(BattleScene::createScene());
            break;
        case sbire::RunPhase::Rest:
            Director::getInstance()->replaceScene(RestScene::createScene());
            break;
        case sbire::RunPhase::Treasure:
            Director::getInstance()->replaceScene(TreasureScene::createScene());
            break;
        default:
            // 领奖和终局只能由战斗结算触发。
            break;
    }
}

// 放弃本局，回主菜单。
void MapScene::onBack(Ref* /*sender*/) {
    Director::getInstance()->replaceScene(MainMenuScene::createScene());
}
