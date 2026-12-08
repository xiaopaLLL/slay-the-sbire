#include "scenes/ResultScene.h"

#include <map>
#include <string>

#include "core/Card.h"
#include "data/CardLibrary.h"
#include "data/CharacterLibrary.h"
#include "data/RelicLibrary.h"
#include "run/GameSession.h"
#include "scenes/MainMenuScene.h"
#include "scenes/MapScene.h"
#include "ui/Theme.h"

USING_NS_CC;

namespace {

std::string deckSummary(const std::vector<std::string>& deck) {
    std::map<std::string, int> counts;
    for (const auto& id : deck) {
        if (auto card = ember::CardLibrary::create(id)) {
            ++counts[card->name()];
        }
    }

    std::string text;
    for (const auto& entry : counts) {
        if (!text.empty()) {
            text += "  ";
        }
        text += entry.first + "×" + std::to_string(entry.second);
    }
    return text;
}

}  // namespace

ResultScene* ResultScene::createScene(bool victory) {
    auto* scene = new ResultScene();
    if (scene->initWithVictory(victory)) {
        scene->autorelease();
        return scene;
    }
    delete scene;
    return nullptr;
}

bool ResultScene::initWithVictory(bool victory) {
    if (!Scene::init()) {
        return false;
    }

    victory_ = victory;
    auto& session = ember::GameSession::instance();
    const auto& run = session.run();

    emberui::addBackground(this);

    auto* title = emberui::makeLabel(victory ? "通关！" : "挑战失败", 54,
                                     victory ? emberui::kAccent : emberui::kDanger);
    title->setPosition(Vec2(emberui::kWidth / 2.0f, 560.0f));
    addChild(title);

    auto* subtitle = emberui::makeLabel(
        victory ? "你击败了余烬骑士，灰烬回廊的火焰熄灭了。"
                : "你在灰烬回廊中倒下了。调整牌组，再试一次。",
        20, emberui::kMuted);
    subtitle->setPosition(Vec2(emberui::kWidth / 2.0f, 505.0f));
    addChild(subtitle);

    auto* panel = emberui::makePanel(820.0f, 270.0f, emberui::kPanel);
    panel->setPosition(Vec2(emberui::kWidth / 2.0f, 360.0f));
    addChild(panel);

    const auto& character = ember::characterDef(run.character());
    auto* stats = emberui::makeWrappedLabel(
        "角色：" + character.name + "\n生命：" + std::to_string(run.hp()) + "/" +
            std::to_string(run.maxHp()) + "\n战斗胜利：" +
            std::to_string(run.battlesWon()) + " 场\n新增卡牌：" +
            std::to_string(run.cardsAdded()) + " 张\n最终牌组：" +
            std::to_string(run.deck().size()) + " 张",
        20, 760.0f, emberui::kText);
    stats->setAnchorPoint(Vec2(0.0f, 1.0f));
    stats->setPosition(Vec2(emberui::kWidth / 2.0f - 380.0f, 470.0f));
    addChild(stats);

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
    relicText += "\n\n最终牌组构成：\n" + deckSummary(run.deck());

    auto* deck = emberui::makeWrappedLabel(relicText, 15, 380.0f, emberui::kMuted);
    deck->setAnchorPoint(Vec2(0.0f, 1.0f));
    deck->setPosition(Vec2(emberui::kWidth / 2.0f + 20.0f, 470.0f));
    addChild(deck);

    auto* menu = Menu::create();
    menu->setPosition(Vec2::ZERO);
    addChild(menu);

    auto* restartItem = emberui::makeButton("再来一局", 24,
                                            CC_CALLBACK_1(ResultScene::onRestart, this));
    restartItem->setPosition(Vec2(500.0f, 170.0f));
    menu->addChild(restartItem);

    auto* menuItem = emberui::makeButton("返回主菜单", 22,
                                         CC_CALLBACK_1(ResultScene::onMenu, this),
                                         emberui::kMuted);
    menuItem->setPosition(Vec2(780.0f, 170.0f));
    menu->addChild(menuItem);

    return true;
}

void ResultScene::onRestart(Ref* /*sender*/) {
    ember::GameSession::instance().startNewRun(ember::CharacterId::LanternKeeper);
    Director::getInstance()->replaceScene(MapScene::createScene());
}

void ResultScene::onMenu(Ref* /*sender*/) {
    Director::getInstance()->replaceScene(MainMenuScene::createScene());
}
