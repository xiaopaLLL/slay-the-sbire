// =============================================================================
// 文件：Classes/scenes/TreasureScene.cpp
// 职责：宝箱场景实现。
// 说明：展示会话准备的一件未拥有遗物，拾取后可以继续前进。
// 调用关系：使用 GameSession::relicRewards/claimRelic；Director::replaceScene 回地图。
// =============================================================================

#include "scenes/TreasureScene.h"

#include <string>

#include "core/Relic.h"
#include "data/RelicLibrary.h"
#include "run/GameSession.h"
#include "scenes/MapScene.h"
#include "ui/Theme.h"

USING_NS_CC;

Scene* TreasureScene::createScene() {
    return TreasureScene::create();
}

// 宝箱 UI：随机未拥有遗物，展示名称/描述。
bool TreasureScene::init() {
    if (!Scene::init()) {
        return false;
    }

    auto& session = sbire::GameSession::instance();
    sbireui::addBackground(this);
    sbireui::addTitle(this, "宝箱", 620.0f);

    auto* panel = sbireui::makePanel(760.0f, 300.0f, sbireui::kPanel);
    panel->setPosition(Vec2(sbireui::kWidth / 2.0f, 380.0f));
    addChild(panel);

    // 重建场景仍然读取同一件遗物，按钮只复制显示所需的 ID。
    const auto& relics = session.relicRewards();
    if (!relics.empty()) {
        relicId_ = relics.front();
    }

    if (relicId_.empty()) {
        auto* empty =
            sbireui::makeLabel("宝箱是空的——你已经收集了本层所有遗物。", 20, sbireui::kMuted);
        empty->setPosition(Vec2(sbireui::kWidth / 2.0f, 400.0f));
        addChild(empty);
    } else {
        const auto relic = sbire::createRelic(relicId_);
        auto* name = sbireui::makeLabel("发现遗物：" + (relic ? relic->name() : relicId_), 26,
                                        sbireui::kAccent);
        name->setPosition(Vec2(sbireui::kWidth / 2.0f, 450.0f));
        addChild(name);

        auto* description = sbireui::makeWrappedLabel(relic ? relic->description() : "", 18, 640.0f,
                                                      sbireui::kText);
        description->setAlignment(TextHAlignment::CENTER);
        description->setPosition(Vec2(sbireui::kWidth / 2.0f, 390.0f));
        addChild(description);
    }

    infoLabel_ = sbireui::makeLabel("", 18, sbireui::kHeal);
    infoLabel_->setPosition(Vec2(sbireui::kWidth / 2.0f, 320.0f));
    addChild(infoLabel_);

    auto* menu = Menu::create();
    menu->setPosition(Vec2::ZERO);
    addChild(menu);

    pickupItem_ = sbireui::makeButton("拾取遗物", 24, CC_CALLBACK_1(TreasureScene::onPickup, this));
    pickupItem_->setPosition(Vec2(500.0f, 230.0f));
    pickupItem_->setEnabled(!relicId_.empty());
    menu->addChild(pickupItem_);

    leaveItem_ = sbireui::makeButton("离开", 22, CC_CALLBACK_1(TreasureScene::onLeave, this),
                                     sbireui::kMuted);
    leaveItem_->setPosition(Vec2(780.0f, 230.0f));
    menu->addChild(leaveItem_);

    return true;
}

// 拾取：GameSession::claimRelic，按钮改为「继续前进」。
void TreasureScene::onPickup(Ref* /*sender*/) {
    if (picked_ || relicId_.empty()) {
        return;
    }

    auto& session = sbire::GameSession::instance();
    if (session.claimRelic(relicId_)) {
        picked_ = true;
        infoLabel_->setString("已获得遗物：「" + sbire::relicName(relicId_) + "」");
        pickupItem_->setEnabled(false);
        leaveItem_->setString("继续前进");
    }
}

// 离开宝箱，回 MapScene。
void TreasureScene::onLeave(Ref* /*sender*/) {
    // 已拾取时会话已经回到 Map。未拾取（含空宝箱）则显式放弃本次机会。
    auto& session = sbire::GameSession::instance();
    if (picked_ ? session.phase() == sbire::RunPhase::Map : session.leaveRoom()) {
        Director::getInstance()->replaceScene(MapScene::createScene());
    }
}
