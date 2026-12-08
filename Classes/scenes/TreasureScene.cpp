#include "scenes/TreasureScene.h"

#include <string>

#include "core/Relic.h"
#include "data/RelicLibrary.h"
#include "run/GameSession.h"
#include "scenes/MapScene.h"
#include "ui/Theme.h"

USING_NS_CC;

Scene* TreasureScene::createScene() { return TreasureScene::create(); }

bool TreasureScene::init() {
    if (!Scene::init()) {
        return false;
    }

    auto& session = ember::GameSession::instance();
    emberui::addBackground(this);
    emberui::addTitle(this, "宝箱", 620.0f);

    auto* panel = emberui::makePanel(760.0f, 300.0f, emberui::kPanel);
    panel->setPosition(Vec2(emberui::kWidth / 2.0f, 380.0f));
    addChild(panel);

    const auto relics = session.rollRelicRewards(1);
    if (!relics.empty()) {
        relicId_ = relics.front();
    }

    if (relicId_.empty()) {
        auto* empty = emberui::makeLabel("宝箱是空的——你已经收集了本层所有遗物。", 20,
                                         emberui::kMuted);
        empty->setPosition(Vec2(emberui::kWidth / 2.0f, 400.0f));
        addChild(empty);
    } else {
        const auto relic = ember::createRelic(relicId_);
        auto* name = emberui::makeLabel("发现遗物：" + (relic ? relic->name() : relicId_), 26,
                                        emberui::kAccent);
        name->setPosition(Vec2(emberui::kWidth / 2.0f, 450.0f));
        addChild(name);

        auto* description = emberui::makeWrappedLabel(relic ? relic->description() : "", 18,
                                                      640.0f, emberui::kText);
        description->setAlignment(TextHAlignment::CENTER);
        description->setPosition(Vec2(emberui::kWidth / 2.0f, 390.0f));
        addChild(description);
    }

    infoLabel_ = emberui::makeLabel("", 18, emberui::kHeal);
    infoLabel_->setPosition(Vec2(emberui::kWidth / 2.0f, 320.0f));
    addChild(infoLabel_);

    auto* menu = Menu::create();
    menu->setPosition(Vec2::ZERO);
    addChild(menu);

    pickupItem_ = emberui::makeButton("拾取遗物", 24,
                                      CC_CALLBACK_1(TreasureScene::onPickup, this));
    pickupItem_->setPosition(Vec2(500.0f, 230.0f));
    pickupItem_->setEnabled(!relicId_.empty());
    menu->addChild(pickupItem_);

    leaveItem_ = emberui::makeButton("离开", 22, CC_CALLBACK_1(TreasureScene::onLeave, this),
                                     emberui::kMuted);
    leaveItem_->setPosition(Vec2(780.0f, 230.0f));
    menu->addChild(leaveItem_);

    return true;
}

void TreasureScene::onPickup(Ref* /*sender*/) {
    if (picked_ || relicId_.empty()) {
        return;
    }

    auto& session = ember::GameSession::instance();
    if (session.claimRelic(relicId_)) {
        picked_ = true;
        infoLabel_->setString("已获得遗物：「" + ember::relicName(relicId_) + "」");
        pickupItem_->setEnabled(false);
        leaveItem_->setString("继续前进");
    }
}

void TreasureScene::onLeave(Ref* /*sender*/) {
    Director::getInstance()->replaceScene(MapScene::createScene());
}
