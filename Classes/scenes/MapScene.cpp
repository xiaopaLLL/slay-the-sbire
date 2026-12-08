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
#include "ui/Theme.h"

USING_NS_CC;

namespace {

float nodeY(int row) {
    const float rows[5] = {560.0f, 460.0f, 360.0f, 260.0f, 160.0f};
    return row >= 0 && row < 5 ? rows[row] : 160.0f;
}

float nodeX(float column) { return 120.0f + column * 1040.0f; }

}  // namespace

Scene* MapScene::createScene() { return MapScene::create(); }

bool MapScene::init() {
    if (!Scene::init()) {
        return false;
    }

    auto& session = ember::GameSession::instance();
    const auto& run = session.run();
    const auto& map = session.map();

    emberui::addBackground(this);

    auto* title = emberui::makeLabel("第一层 · 灰烬回廊", 32, emberui::kAccent);
    title->setPosition(Vec2(emberui::kWidth / 2.0f, 678.0f));
    addChild(title);

    const auto& character = ember::characterDef(run.character());
    auto* status = emberui::makeLabel(
        character.name + "   HP " + std::to_string(run.hp()) + "/" +
            std::to_string(run.maxHp()) + "   牌组 " + std::to_string(run.deck().size()) +
            " 张   遗物 " + std::to_string(run.relics().size()) + " 件",
        18, emberui::kText);
    status->setPosition(Vec2(emberui::kWidth / 2.0f, 640.0f));
    addChild(status);

    std::string relicText = "遗物：";
    if (run.relics().empty()) {
        relicText += "无";
    }
    for (std::size_t i = 0; i < run.relics().size(); ++i) {
        if (i > 0) {
            relicText += "、";
        }
        relicText += ember::relicName(run.relics()[i]);
    }
    auto* relics = emberui::makeLabel(relicText, 15, emberui::kBlock);
    relics->setPosition(Vec2(emberui::kWidth / 2.0f, 612.0f));
    addChild(relics);

    auto* hint = emberui::makeLabel(
        "单条直线：战斗 → 精英 → 宝箱 → 营火 → 首领；点击高亮节点前进", 15,
        emberui::kMuted);
    hint->setPosition(Vec2(emberui::kWidth / 2.0f, 586.0f));
    addChild(hint);

    // 先画连线，再放节点按钮。
    auto* lines = DrawNode::create();
    lines->setPosition(Vec2::ZERO);
    addChild(lines, -1);
    for (const auto& node : map.nodes()) {
        for (int nextId : node.next) {
            const auto& next = map.node(nextId);
            lines->drawLine(Vec2(nodeX(node.column), nodeY(node.row)),
                            Vec2(nodeX(next.column), nodeY(next.row)),
                            Color4F(0.34f, 0.30f, 0.40f, 1.0f));
        }
    }

    const auto options = map.available();
    auto* menu = Menu::create();
    menu->setPosition(Vec2::ZERO);
    addChild(menu);

    for (const auto& node : map.nodes()) {
        const bool available =
            std::find(options.begin(), options.end(), node.id) != options.end();
        const bool current = map.currentNode() == node.id;

        std::string text;
        if (current) {
            text = "◆ " + ember::RunMap::nodeTypeName(node.type);
        } else if (node.visited) {
            text = "✓ " + ember::RunMap::nodeTypeName(node.type);
        } else if (available) {
            text = "▶ " + ember::RunMap::nodeTypeName(node.type);
        } else {
            text = ember::RunMap::nodeTypeName(node.type);
        }

        Color4B color = Color4B(96, 92, 104, 255);
        if (current) {
            color = emberui::kText;
        } else if (node.visited) {
            color = emberui::kMuted;
        } else if (available) {
            color = emberui::kAccent;
        }

        auto* label = emberui::makeLabel(
            text, node.type == ember::NodeType::Boss ? 24 : 20, color);
        auto* item = MenuItemLabel::create(label, [this, id = node.id](Ref*) {
            onNodeClicked(id);
        });
        item->setPosition(Vec2(nodeX(node.column), nodeY(node.row)));
        item->setEnabled(available);
        menu->addChild(item);
    }

    auto* backItem = emberui::makeButton(
        "返回主菜单", 18, CC_CALLBACK_1(MapScene::onBack, this), emberui::kMuted);
    backItem->setPosition(Vec2(100.0f, 34.0f));
    menu->addChild(backItem);

    auto* progress = emberui::makeLabel("路线：单条直线，依次前进", 14, emberui::kMuted);
    progress->setPosition(Vec2(emberui::kWidth - 130.0f, 34.0f));
    addChild(progress);

    return true;
}

void MapScene::onNodeClicked(int nodeId) {
    auto& session = ember::GameSession::instance();
    const ember::NodeType type = session.map().node(nodeId).type;
    if (!session.enterNode(nodeId)) {
        return;
    }
    switch (type) {
        case ember::NodeType::Battle:
        case ember::NodeType::Elite:
        case ember::NodeType::Boss:
            Director::getInstance()->replaceScene(BattleScene::createScene());
            break;
        case ember::NodeType::Rest:
            Director::getInstance()->replaceScene(RestScene::createScene());
            break;
        case ember::NodeType::Treasure:
            Director::getInstance()->replaceScene(TreasureScene::createScene());
            break;
    }
}

void MapScene::onBack(Ref* /*sender*/) {
    Director::getInstance()->replaceScene(MainMenuScene::createScene());
}
