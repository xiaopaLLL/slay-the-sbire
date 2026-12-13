// =============================================================================
// 文件：Classes/scenes/BattleScene.cpp
// 职责：战斗场景实现。
// 说明：创建敌人面板/手牌/日志，处理选牌、目标选择、异步出牌队列和胜负场景切换。
// 调用关系：读取 GameSession::battle()；调用 BattleEngine 的 playCard/resolveNextCard/endTurn。
// =============================================================================

#include "scenes/BattleScene.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <unordered_set>
#include <vector>

#include "core/BattleEngine.h"
#include "core/Card.h"
#include "core/CardFactory.h"
#include "core/Enemy.h"
#include "core/Relic.h"
#include "run/GameSession.h"
#include "scenes/MainMenuScene.h"
#include "scenes/ResultScene.h"
#include "scenes/RewardScene.h"
#include "services/AudioService.h"
#include "services/GameSettings.h"
#include "services/ResourcePackManager.h"
#include "ui/Bar.h"
#include "ui/BattleBoardView.h"
#include "ui/CardWidget.h"
#include "ui/Theme.h"

USING_NS_CC;

namespace {

// 三段式主布局几何常数（1280x720）
constexpr float kTopBarY = 656.0f;
constexpr float kTopBarHeight = sbireui::kHeight - kTopBarY;  // 64px

constexpr float kStageY = 220.0f;
constexpr float kStageHeight = 432.0f;  // y: 220..652

constexpr float kBottomDockHeight = 216.0f;  // y: 0..216
constexpr float kBaseHandSpacing = 124.0f;
constexpr float kMaxHandSpan = 860.0f;
constexpr float kHandY = 104.0f;
constexpr float kHandSelectedLift = 16.0f;

// 右侧弹出抽屉几何常数
constexpr float kDrawerWidth = 364.0f;
constexpr float kDrawerHeight = kTopBarY;
constexpr float kDrawerAnimDuration = 0.22f;

// 舞台中央半透明结算队列几何常数（参考杀戮尖塔 2 居中半透明表现）
constexpr float kQueueCenterX = sbireui::kWidth * 0.5f;  // 640
constexpr float kQueueCenterY = 426.0f;                  // 舞台视觉中心
constexpr float kQueueSlotOffsetX = 106.0f;              // 队列第 1 张等待卡相对中央激活卡的偏移
constexpr float kQueueSlotSpacingX = 74.0f;              // 后续排队卡的水平间隔
constexpr float kQueueBannerY = 318.0f;                  // 半透明队列提示胶囊位置

constexpr GLubyte kActiveCardOpacity = 192;              // 中央激活卡半透明（清晰可见且透出背后棋子）
constexpr float kActiveCardScale = 0.96f;

constexpr float kDiscardTargetX = 250.0f;
constexpr float kDiscardTargetY = 34.0f;
constexpr float kCardFlyInDuration = 0.20f;
constexpr float kCardFinishDuration = 0.20f;
constexpr float kQueueSlideDuration = 0.14f;

constexpr int kActionTagMove = 101;
constexpr int kActionTagScale = 102;
constexpr int kActionTagFade = 103;

float calcHandSpacing(int count) {
    if (count <= 1) {
        return kBaseHandSpacing;
    }
    return std::min(kBaseHandSpacing, kMaxHandSpan / static_cast<float>(count - 1));
}

Vec2 calcHandCardPosition(int index, int count, bool selected = false) {
    const float spacing = calcHandSpacing(count);
    const float span = static_cast<float>(std::max(0, count - 1)) * spacing;
    const float startX = sbireui::kWidth * 0.5f - span * 0.5f;
    return Vec2(startX + static_cast<float>(index) * spacing,
                kHandY + (selected ? kHandSelectedLift : 0.0f));
}

std::uint32_t hashStringSeed(const std::string& text) {
    std::uint32_t h = 2166136261u;
    for (unsigned char ch : text) {
        h ^= ch;
        h *= 16777619u;
    }
    return h == 0u ? 1337u : h;
}

void setLabelTextIfChanged(Label* label, const std::string& text) {
    if (label != nullptr && label->getString() != text) {
        label->setString(text);
    }
}

void setLabelColorIfChanged(Label* label, const Color4B& color) {
    if (label != nullptr && label->getTextColor() != color) {
        label->setTextColor(color);
    }
}

void setLabelIfChanged(Label* label, const std::string& text, const Color4B& color) {
    setLabelTextIfChanged(label, text);
    setLabelColorIfChanged(label, color);
}

Node* makeTranslucentQueueCard(const sbire::Card& card, GLubyte initialOpacity) {
    auto* widget = sbireui::CardWidget::create(card, true, nullptr);
    if (widget == nullptr) {
        return nullptr;
    }
    // 队列展示卡完全点击穿透，绝不阻挡玩家继续点击手牌或背后敌人棋子。
    Director::getInstance()->getEventDispatcher()->removeEventListenersForTarget(widget);
    widget->setCascadeOpacityEnabled(true);
    widget->setOpacity(initialOpacity);
    return widget;
}

}  // namespace

Scene* BattleScene::createScene() {
    return BattleScene::create();
}

bool BattleScene::init() {
    if (!Scene::init()) {
        return false;
    }

    session_ = &sbire::GameSession::instance();
    if (session_->phase() != sbire::RunPhase::Battle || !session_->hasBattle()) {
        Director::getInstance()->replaceScene(MainMenuScene::createScene());
        return false;
    }
    engine_ = &session_->battle();
    boardLayoutSeed_ = hashStringSeed(session_->encounter().name + "#" +
                                      std::to_string(engine_->state().enemies().size()));

    sbireui::addBackground(this);
    buildUi();
    preloadDeckSfx();
    refresh();
    scheduleUpdate();
    return true;
}

void BattleScene::preloadDeckSfx() {
    if (session_ == nullptr || engine_ == nullptr) {
        return;
    }
    // 统计牌组中各卡牌张数：多张同名卡（如斩击/防御）预开 2 条并发通道，支持连打叠播且零延迟同步。
    std::unordered_map<std::string, int> counts;
    for (const auto& cardId : session_->run().deck()) {
        ++counts[cardId];
    }
    for (const auto& card : engine_->state().deck().hand()) {
        if (card && counts.find(card->id()) == counts.end()) {
            counts[card->id()] = 1;
        }
    }
    for (const auto& pair : counts) {
        if (auto card = sbire::createCard(pair.first)) {
            const int copies = pair.second >= 2 ? 2 : 1;
            sbireui::AudioService::instance().preloadCardSfx(*card, copies);
        }
    }
}

void BattleScene::buildUi() {
    buildBattleStage();
    buildBottomHandArea();
    buildTopBar();
    buildSideDrawer();
}

void BattleScene::buildTopBar() {
    auto* topRoot = Node::create();
    topRoot->setPosition(Vec2::ZERO);
    addChild(topRoot, 30);

    auto* barBg = LayerColor::create(Color4B(24, 20, 34, 246), sbireui::kWidth, kTopBarHeight);
    barBg->setAnchorPoint(Vec2(0.0f, 0.0f));
    barBg->setPosition(Vec2(0.0f, kTopBarY));
    topRoot->addChild(barBg, 0);

    auto* bottomLine = LayerColor::create(Color4B(82, 72, 102, 230), sbireui::kWidth, 2.0f);
    bottomLine->setAnchorPoint(Vec2(0.0f, 0.0f));
    bottomLine->setPosition(Vec2(0.0f, kTopBarY));
    topRoot->addChild(bottomLine, 1);

    // 左侧：返回主菜单 + 遭遇名与回合数
    auto* topMenu = Menu::create();
    topMenu->setPosition(Vec2::ZERO);
    topRoot->addChild(topMenu, 3);

    auto* backItem = sbireui::makeButton("← 主菜单", 16, CC_CALLBACK_1(BattleScene::onBack, this),
                                         sbireui::kMuted);
    backItem->setPosition(Vec2(58.0f, kTopBarY + kTopBarHeight * 0.5f));
    topMenu->addChild(backItem);

    auto* leftSep = LayerColor::create(Color4B(68, 58, 86, 200), 1.0f, 36.0f);
    leftSep->setPosition(Vec2(114.0f, kTopBarY + 14.0f));
    topRoot->addChild(leftSep, 1);

    titleLabel_ = sbireui::makeLabel("", 17, sbireui::kAccent);
    titleLabel_->setAnchorPoint(Vec2(0.0f, 0.5f));
    titleLabel_->setPosition(Vec2(128.0f, kTopBarY + kTopBarHeight * 0.5f));
    topRoot->addChild(titleLabel_, 2);

    // 中部：玩家名称、HP 血条/数值、护盾/中毒概览、遗物摘要
    auto* midSep = LayerColor::create(Color4B(68, 58, 86, 200), 1.0f, 40.0f);
    midSep->setPosition(Vec2(416.0f, kTopBarY + 12.0f));
    topRoot->addChild(midSep, 1);

    playerNameLabel_ = sbireui::makeLabel("", 16, sbireui::kText);
    playerNameLabel_->setAnchorPoint(Vec2(0.0f, 0.5f));
    playerNameLabel_->setPosition(Vec2(432.0f, kTopBarY + 44.0f));
    topRoot->addChild(playerNameLabel_, 2);

    playerHpBar_ = sbireui::Bar::create(168.0f, 15.0f, sbireui::kHeal);
    playerHpBar_->setPosition(Vec2(616.0f, kTopBarY + 44.0f));
    topRoot->addChild(playerHpBar_, 2);

    playerHpLabel_ = sbireui::makeLabel("", 12, sbireui::kText);
    playerHpLabel_->setPosition(Vec2(616.0f, kTopBarY + 44.0f));
    topRoot->addChild(playerHpLabel_, 3);

    playerStatusLabel_ = sbireui::makeLabel("", 14, sbireui::kMuted);
    playerStatusLabel_->setAnchorPoint(Vec2(0.0f, 0.5f));
    playerStatusLabel_->setPosition(Vec2(716.0f, kTopBarY + 44.0f));
    topRoot->addChild(playerStatusLabel_, 2);

    relicLabel_ = sbireui::makeLabel("", 13, sbireui::kBlock);
    relicLabel_->setAnchorPoint(Vec2(0.0f, 0.5f));
    relicLabel_->setPosition(Vec2(432.0f, kTopBarY + 18.0f));
    topRoot->addChild(relicLabel_, 2);

    // 右侧：「队列 / 日志」侧边抽屉开关按钮
    constexpr float kBtnW = 216.0f;
    constexpr float kBtnH = 38.0f;
    constexpr float kBtnX = sbireui::kWidth - kBtnW * 0.5f - 18.0f;
    constexpr float kBtnY = kTopBarY + kTopBarHeight * 0.5f;

    drawerToggleBorder_ = LayerColor::create(Color4B(94, 84, 114, 240), kBtnW + 4.0f, kBtnH + 4.0f);
    drawerToggleBorder_->setIgnoreAnchorPointForPosition(false);
    drawerToggleBorder_->setAnchorPoint(Vec2(0.5f, 0.5f));
    drawerToggleBorder_->setPosition(Vec2(kBtnX, kBtnY));
    topRoot->addChild(drawerToggleBorder_, 1);

    drawerToggleBg_ = LayerColor::create(Color4B(40, 34, 54, 255), kBtnW, kBtnH);
    drawerToggleBg_->setIgnoreAnchorPointForPosition(false);
    drawerToggleBg_->setAnchorPoint(Vec2(0.5f, 0.5f));
    drawerToggleBg_->setPosition(Vec2(kBtnX, kBtnY));
    topRoot->addChild(drawerToggleBg_, 2);

    drawerToggleLabel_ = sbireui::makeLabel("◂ 队列 · 日志", 15, sbireui::kText);
    drawerToggleLabel_->setPosition(Vec2(kBtnX, kBtnY));
    topRoot->addChild(drawerToggleLabel_, 3);

    auto* toggleListener = EventListenerTouchOneByOne::create();
    toggleListener->setSwallowTouches(true);
    toggleListener->onTouchBegan = [this](Touch* touch, Event*) {
        if (drawerToggleBg_ == nullptr || drawerToggleBg_->getParent() == nullptr) {
            return false;
        }
        const Vec2 local = drawerToggleBg_->getParent()->convertToNodeSpace(touch->getLocation());
        return drawerToggleBg_->getBoundingBox().containsPoint(local);
    };
    toggleListener->onTouchEnded = [this](Touch* touch, Event*) {
        if (drawerToggleBg_ == nullptr || drawerToggleBg_->getParent() == nullptr) {
            return;
        }
        const Vec2 local = drawerToggleBg_->getParent()->convertToNodeSpace(touch->getLocation());
        if (drawerToggleBg_->getBoundingBox().containsPoint(local)) {
            toggleDrawer();
        }
    };
    Director::getInstance()->getEventDispatcher()->addEventListenerWithSceneGraphPriority(
        toggleListener, drawerToggleBg_);
}

void BattleScene::buildBattleStage() {
    boardView_ = sbireui::BattleBoardView::create(sbireui::kWidth, kStageHeight);
    boardView_->setPosition(Vec2(0.0f, kStageY));
    boardView_->setEnemyClickCallback([this](const std::string& id) {
        if (!transitioning_) {
            pendingEnemyClickId_ = id;
        }
    });
    addChild(boardView_, 5);
}

void BattleScene::buildBottomHandArea() {
    // 底部手牌区深色托盘，清晰区分舞台与操作区。
    auto* dockBg = LayerColor::create(Color4B(24, 20, 32, 236), sbireui::kWidth, kBottomDockHeight);
    dockBg->setAnchorPoint(Vec2(0.0f, 0.0f));
    dockBg->setPosition(Vec2::ZERO);
    addChild(dockBg, 15);

    auto* dockTopLine = LayerColor::create(Color4B(76, 66, 94, 220), sbireui::kWidth, 2.0f);
    dockTopLine->setAnchorPoint(Vec2(0.0f, 0.0f));
    dockTopLine->setPosition(Vec2(0.0f, kBottomDockHeight));
    addChild(dockTopLine, 16);

    handLayer_ = Node::create();
    handLayer_->setPosition(Vec2::ZERO);
    addChild(handLayer_, 20);

    // 舞台中央半透明结算队列层（位于棋盘与 HUD 之上、抽屉之下，全穿透不阻塞点选）
    resolveLayer_ = Node::create();
    resolveLayer_->setPosition(Vec2::ZERO);
    addChild(resolveLayer_, 35);

    // 中央半透明队列提示胶囊（仅在存在待结算牌/挂起结束回合时显示）
    constexpr float kBannerW = 248.0f;
    constexpr float kBannerH = 26.0f;
    queueBannerRoot_ = Node::create();
    queueBannerRoot_->setPosition(Vec2(kQueueCenterX, kQueueBannerY));
    queueBannerRoot_->setCascadeOpacityEnabled(true);
    queueBannerRoot_->setVisible(false);
    resolveLayer_->addChild(queueBannerRoot_, 120);

    auto* bannerBorder =
        LayerColor::create(Color4B(238, 176, 88, 125), kBannerW + 2.0f, kBannerH + 2.0f);
    bannerBorder->setIgnoreAnchorPointForPosition(false);
    bannerBorder->setAnchorPoint(Vec2(0.5f, 0.5f));
    queueBannerRoot_->addChild(bannerBorder, 0);

    auto* bannerBg = LayerColor::create(Color4B(18, 15, 26, 155), kBannerW, kBannerH);
    bannerBg->setIgnoreAnchorPointForPosition(false);
    bannerBg->setAnchorPoint(Vec2(0.5f, 0.5f));
    queueBannerRoot_->addChild(bannerBg, 1);

    queueBannerLabel_ = sbireui::makeLabel("", 12, Color4B(244, 214, 154, 235));
    queueBannerRoot_->addChild(queueBannerLabel_, 2);

    energyLabel_ = sbireui::makeLabel("", 18, sbireui::kAccent);
    energyLabel_->setAnchorPoint(Vec2(0.0f, 0.0f));
    energyLabel_->setPosition(Vec2(28.0f, 24.0f));
    addChild(energyLabel_, 22);

    pileLabel_ = sbireui::makeLabel("", 14, sbireui::kMuted);
    pileLabel_->setAnchorPoint(Vec2(0.0f, 0.0f));
    pileLabel_->setPosition(Vec2(146.0f, 27.0f));
    addChild(pileLabel_, 22);

    hintLabel_ = sbireui::makeLabel("点击手牌选中，再点敌人棋子或「打出选中」加入结算队列", 14,
                                    sbireui::kMuted);
    hintLabel_->setPosition(Vec2(sbireui::kWidth * 0.5f, 202.0f));
    addChild(hintLabel_, 22);

    auto* bottomMenu = Menu::create();
    bottomMenu->setPosition(Vec2::ZERO);
    addChild(bottomMenu, 25);

    playSelectedItem_ = sbireui::makeButton("打出选中", 21,
                                            CC_CALLBACK_1(BattleScene::onPlaySelected, this),
                                            sbireui::kMuted);
    playSelectedItem_->setPosition(Vec2(1042.0f, 34.0f));
    playSelectedItem_->setEnabled(false);
    bottomMenu->addChild(playSelectedItem_);

    endTurnItem_ = sbireui::makeButton("结束回合", 23, CC_CALLBACK_1(BattleScene::onEndTurn, this));
    endTurnItem_->setPosition(Vec2(1178.0f, 34.0f));
    bottomMenu->addChild(endTurnItem_);
}

void BattleScene::buildSideDrawer() {
    // 抽屉外半透明遮罩（默认隐藏，展开后点击遮罩区即可平滑收起抽屉）
    drawerBackdrop_ = LayerColor::create(Color4B(8, 6, 14, 120), sbireui::kWidth, kDrawerHeight);
    drawerBackdrop_->setAnchorPoint(Vec2(0.0f, 0.0f));
    drawerBackdrop_->setPosition(Vec2::ZERO);
    drawerBackdrop_->setVisible(false);
    drawerBackdrop_->setOpacity(0);
    addChild(drawerBackdrop_, 48);

    auto* backdropListener = EventListenerTouchOneByOne::create();
    backdropListener->setSwallowTouches(true);
    backdropListener->onTouchBegan = [this](Touch* touch, Event*) {
        if (!drawerOpen_ || touch == nullptr) {
            return false;
        }
        return touch->getLocation().y < kTopBarY;
    };
    backdropListener->onTouchEnded = [this](Touch*, Event*) {
        if (drawerOpen_) {
            setDrawerOpen(false, true);
        }
    };
    Director::getInstance()->getEventDispatcher()->addEventListenerWithSceneGraphPriority(
        backdropListener, drawerBackdrop_);

    // 抽屉主面板（默认停靠在屏幕右侧外，完全不占用中部战斗区空间）
    drawerPanel_ = Node::create();
    drawerPanel_->setContentSize(Size(kDrawerWidth, kDrawerHeight));
    drawerPanel_->setAnchorPoint(Vec2(0.0f, 0.0f));
    drawerPanel_->setPosition(Vec2(sbireui::kWidth, 0.0f));
    drawerPanel_->setVisible(false);
    addChild(drawerPanel_, 50);

    auto* panelBg = LayerColor::create(Color4B(30, 25, 42, 250), kDrawerWidth, kDrawerHeight);
    panelBg->setAnchorPoint(Vec2(0.0f, 0.0f));
    drawerPanel_->addChild(panelBg, 0);

    auto* leftEdge = LayerColor::create(Color4B(116, 98, 142, 240), 3.0f, kDrawerHeight);
    leftEdge->setAnchorPoint(Vec2(0.0f, 0.0f));
    drawerPanel_->addChild(leftEdge, 1);

    // 拦截抽屉自身区域触摸，防止误点背后棋子或手牌
    auto* panelSwallow = EventListenerTouchOneByOne::create();
    panelSwallow->setSwallowTouches(true);
    panelSwallow->onTouchBegan = [this](Touch* touch, Event*) {
        if (!drawerOpen_ || drawerPanel_ == nullptr) {
            return false;
        }
        const Vec2 local = drawerPanel_->convertToNodeSpace(touch->getLocation());
        return local.x >= 0.0f && local.x <= kDrawerWidth && local.y >= 0.0f &&
               local.y <= kDrawerHeight;
    };
    Director::getInstance()->getEventDispatcher()->addEventListenerWithSceneGraphPriority(
        panelSwallow, panelBg);

    // 抽屉标题栏
    constexpr float kHeaderH = 44.0f;
    auto* headerBg = LayerColor::create(Color4B(42, 35, 58, 255), kDrawerWidth, kHeaderH);
    headerBg->setAnchorPoint(Vec2(0.0f, 0.0f));
    headerBg->setPosition(Vec2(0.0f, kDrawerHeight - kHeaderH));
    drawerPanel_->addChild(headerBg, 2);

    auto* drawerTitle = sbireui::makeLabel("队列与战斗日志", 16, sbireui::kAccent);
    drawerTitle->setAnchorPoint(Vec2(0.0f, 0.5f));
    drawerTitle->setPosition(Vec2(18.0f, kDrawerHeight - kHeaderH * 0.5f));
    drawerPanel_->addChild(drawerTitle, 3);

    auto* drawerMenu = Menu::create();
    drawerMenu->setPosition(Vec2::ZERO);
    drawerPanel_->addChild(drawerMenu, 4);

    auto* closeBtn = sbireui::makeButton("×", 24, [this](Ref*) { setDrawerOpen(false, true); },
                                         sbireui::kMuted);
    closeBtn->setPosition(Vec2(kDrawerWidth - 24.0f, kDrawerHeight - kHeaderH * 0.5f));
    drawerMenu->addChild(closeBtn);

    // 上半区：待结算队列
    auto* queueHeader = sbireui::makeLabel("待结算队列", 14, sbireui::kAccent);
    queueHeader->setAnchorPoint(Vec2(0.0f, 1.0f));
    queueHeader->setPosition(Vec2(18.0f, kDrawerHeight - kHeaderH - 12.0f));
    drawerPanel_->addChild(queueHeader, 3);

    queueStatusLabel_ = sbireui::makeWrappedLabel("", 13, kDrawerWidth - 36.0f, sbireui::kMuted);
    queueStatusLabel_->setAnchorPoint(Vec2(0.0f, 1.0f));
    queueStatusLabel_->setPosition(Vec2(18.0f, kDrawerHeight - kHeaderH - 36.0f));
    drawerPanel_->addChild(queueStatusLabel_, 3);

    // 中部分割线
    constexpr float kSplitY = 412.0f;
    auto* divider = LayerColor::create(Color4B(78, 68, 98, 220), kDrawerWidth - 32.0f, 2.0f);
    divider->setAnchorPoint(Vec2(0.0f, 0.0f));
    divider->setPosition(Vec2(16.0f, kSplitY));
    drawerPanel_->addChild(divider, 2);

    // 下半区：战斗日志
    auto* logHeader = sbireui::makeLabel("战斗日志（最近记录）", 14, sbireui::kAccent);
    logHeader->setAnchorPoint(Vec2(0.0f, 1.0f));
    logHeader->setPosition(Vec2(18.0f, kSplitY - 12.0f));
    drawerPanel_->addChild(logHeader, 3);

    logLabel_ = sbireui::makeWrappedLabel("", 12, kDrawerWidth - 36.0f, sbireui::kMuted);
    logLabel_->setAnchorPoint(Vec2(0.0f, 1.0f));
    logLabel_->setPosition(Vec2(18.0f, kSplitY - 36.0f));
    drawerPanel_->addChild(logLabel_, 3);
}

void BattleScene::toggleDrawer() {
    setDrawerOpen(!drawerOpen_, true);
}

void BattleScene::setDrawerOpen(bool open, bool animated) {
    drawerOpen_ = open;
    if (open) {
        refreshLogLabel(true);
        refreshQueuePanel();
    } else {
        refreshDrawerButton();
    }

    if (drawerPanel_ == nullptr || drawerBackdrop_ == nullptr) {
        return;
    }

    drawerPanel_->stopAllActions();
    drawerBackdrop_->stopAllActions();

    const float targetX = open ? (sbireui::kWidth - kDrawerWidth) : sbireui::kWidth;
    const float duration =
        animated ? std::max(0.04f, kDrawerAnimDuration *
                                       sbireui::GameSettings::instance().battleAnimationScale())
                 : 0.0f;

    if (open) {
        drawerPanel_->setVisible(true);
        drawerBackdrop_->setVisible(true);
        if (duration <= 0.0f) {
            drawerPanel_->setPositionX(targetX);
            drawerBackdrop_->setOpacity(120);
        } else {
            drawerPanel_->runAction(
                EaseCubicActionOut::create(MoveTo::create(duration, Vec2(targetX, 0.0f))));
            drawerBackdrop_->runAction(FadeTo::create(duration, 120));
        }
    } else {
        if (duration <= 0.0f) {
            drawerPanel_->setPositionX(targetX);
            drawerPanel_->setVisible(false);
            drawerBackdrop_->setOpacity(0);
            drawerBackdrop_->setVisible(false);
        } else {
            drawerPanel_->runAction(Sequence::create(
                EaseCubicActionIn::create(MoveTo::create(duration, Vec2(targetX, 0.0f))),
                CallFunc::create([this]() {
                    if (!drawerOpen_ && drawerPanel_ != nullptr) {
                        drawerPanel_->setVisible(false);
                    }
                }),
                nullptr));
            drawerBackdrop_->runAction(Sequence::create(
                FadeTo::create(duration, 0),
                CallFunc::create([this]() {
                    if (!drawerOpen_ && drawerBackdrop_ != nullptr) {
                        drawerBackdrop_->setVisible(false);
                    }
                }),
                nullptr));
        }
    }
}

void BattleScene::syncCenterQueueVisuals(const Vec2* newCardStartPos, Node* recycledCardNode) {
    if (resolveLayer_ == nullptr || engine_ == nullptr) {
        if (recycledCardNode != nullptr) {
            recycledCardNode->release();
        }
        return;
    }

    const auto& entries = engine_->playQueue().entries();

    // 收集引擎队列中仍在等待展示的序号集合（排除已在中央激活槽的牌）。
    std::unordered_set<std::uint64_t> activeWaitingIds;
    for (const auto& entry : entries) {
        if (entry.sequenceId != activeSequenceId_) {
            activeWaitingIds.insert(entry.sequenceId);
        }
    }

    // 移除已被取消或已离开等待区的旧表现卡
    for (auto it = queuedCardVisuals_.begin(); it != queuedCardVisuals_.end();) {
        if (activeWaitingIds.find(it->sequenceId) == activeWaitingIds.end()) {
            if (it->node != nullptr) {
                it->node->removeFromParent();
            }
            it = queuedCardVisuals_.erase(it);
        } else {
            ++it;
        }
    }

    // 为新入队的卡牌挂入半透明展示卡（优先直接复用刚从手牌移出的 CardWidget，零重建、零 GDI 刷屏）
    for (const auto& entry : entries) {
        if (entry.card == nullptr || entry.sequenceId == activeSequenceId_) {
            continue;
        }
        bool exists = false;
        for (const auto& vis : queuedCardVisuals_) {
            if (vis.sequenceId == entry.sequenceId) {
                exists = true;
                break;
            }
        }
        if (exists) {
            continue;
        }

        Node* cardNode = nullptr;
        if (recycledCardNode != nullptr && entry.sequenceId == entries.back().sequenceId) {
            cardNode = recycledCardNode;
            recycledCardNode = nullptr;
            resolveLayer_->addChild(cardNode, 40);
            cardNode->release();
        } else {
            cardNode = makeTranslucentQueueCard(*entry.card, 145);
            if (cardNode == nullptr) {
                continue;
            }
            const Vec2 spawnPos =
                newCardStartPos != nullptr ? *newCardStartPos : Vec2(kQueueCenterX, kHandY);
            cardNode->setPosition(spawnPos);
            cardNode->setScale(0.76f);
            resolveLayer_->addChild(cardNode, 40);
        }
        queuedCardVisuals_.push_back({entry.sequenceId, entry.card->name(), cardNode});
    }

    if (recycledCardNode != nullptr) {
        recycledCardNode->release();
    }

    layoutCenterQueueVisuals(true);
}

void BattleScene::layoutCenterQueueVisuals(bool animated) {
    const float animScale = sbireui::GameSettings::instance().battleAnimationScale();
    const float slideDuration = std::max(0.04f, kQueueSlideDuration * animScale);

    // 排队等待中的卡牌排在中央激活卡右侧，越往后越透明微缩（参考杀戮尖塔 2 队列叠放）
    for (std::size_t i = 0; i < queuedCardVisuals_.size(); ++i) {
        Node* node = queuedCardVisuals_[i].node;
        if (node == nullptr) {
            continue;
        }
        const float idx = static_cast<float>(i);
        const Vec2 targetPos(kQueueCenterX + kQueueSlotOffsetX + idx * kQueueSlotSpacingX,
                             kQueueCenterY - 8.0f - idx * 3.0f);
        const float targetScale = std::max(0.62f, 0.78f - idx * 0.05f);
        const GLubyte targetOpacity =
            static_cast<GLubyte>(std::max(96, 152 - static_cast<int>(i) * 16));

        node->setLocalZOrder(50 - static_cast<int>(i));
        if (!animated) {
            node->stopAllActions();
            node->setPosition(targetPos);
            node->setScale(targetScale);
            node->setOpacity(targetOpacity);
        } else {
            node->stopActionByTag(kActionTagMove);
            node->stopActionByTag(kActionTagScale);
            node->stopActionByTag(kActionTagFade);

            auto* moveAct = EaseCubicActionOut::create(MoveTo::create(slideDuration, targetPos));
            moveAct->setTag(kActionTagMove);
            node->runAction(moveAct);

            auto* scaleAct = ScaleTo::create(slideDuration, targetScale);
            scaleAct->setTag(kActionTagScale);
            node->runAction(scaleAct);

            auto* fadeAct = FadeTo::create(slideDuration, targetOpacity);
            fadeAct->setTag(kActionTagFade);
            node->runAction(fadeAct);
        }
    }

    // 更新中央半透明队列状态胶囊
    if (queueBannerRoot_ != nullptr && engine_ != nullptr) {
        const bool hasActive = (activeCardNode_ != nullptr);
        const std::size_t waiting = queuedCardVisuals_.size();
        const bool hasPendingEnd = engine_->hasPendingEndTurn();
        const bool visible = hasActive || waiting > 0 || hasPendingEnd;
        queueBannerRoot_->setVisible(visible);
        if (visible) {
            std::string banner;
            if (hasActive && !activeCardName_.empty()) {
                banner = "结算中：「" + activeCardName_ + "」";
                if (waiting > 0) {
                    banner += "  ·  排队 " + std::to_string(waiting);
                }
            } else if (waiting > 0) {
                banner = "结算队列  ·  待结算 " + std::to_string(waiting) + " 张";
            } else if (hasPendingEnd) {
                banner = "即将结束回合…";
            }
            if (hasPendingEnd && (hasActive || waiting > 0)) {
                banner += " · 随后结束回合";
            }
            setLabelTextIfChanged(queueBannerLabel_, banner);
        }
    }
}

void BattleScene::promoteFrontQueueVisual() {
    clearActiveCardVisual();
    if (engine_ == nullptr || !engine_->hasPendingPlays()) {
        return;
    }

    const auto* front = engine_->playQueue().peekFront();
    if (front == nullptr || front->card == nullptr) {
        return;
    }

    activeSequenceId_ = front->sequenceId;
    activeCardName_ = front->card->name();

    // 优先直接接管等待队列里已经创建好的半透明卡片节点，丝滑滑入屏幕正中央。
    Node* promoted = nullptr;
    for (auto it = queuedCardVisuals_.begin(); it != queuedCardVisuals_.end(); ++it) {
        if (it->sequenceId == front->sequenceId) {
            promoted = it->node;
            queuedCardVisuals_.erase(it);
            break;
        }
    }

    if (promoted == nullptr) {
        promoted = makeTranslucentQueueCard(*front->card, 145);
        if (promoted != nullptr) {
            promoted->setPosition(Vec2(kQueueCenterX, kHandY));
            promoted->setScale(0.76f);
            resolveLayer_->addChild(promoted, 60);
        }
    }

    activeCardNode_ = promoted;
    if (activeCardNode_ != nullptr) {
        activeCardNode_->setLocalZOrder(80);
        activeCardNode_->stopAllActions();
        const float flyInDuration =
            std::max(0.04f, kCardFlyInDuration *
                                sbireui::GameSettings::instance().battleAnimationScale());
        auto* flyIn = Spawn::create(
            EaseCubicActionOut::create(
                MoveTo::create(flyInDuration, Vec2(kQueueCenterX, kQueueCenterY))),
            ScaleTo::create(flyInDuration, kActiveCardScale),
            FadeTo::create(flyInDuration, kActiveCardOpacity), nullptr);
        activeCardNode_->runAction(flyIn);
    }

    layoutCenterQueueVisuals(true);
}

void BattleScene::finishActiveCardVisual() {
    if (activeCardNode_ == nullptr) {
        return;
    }

    const float finishDuration =
        std::max(0.04f, kCardFinishDuration *
                            sbireui::GameSettings::instance().battleAnimationScale());
    activeCardNode_->stopAllActions();
    activeCardNode_->setLocalZOrder(75);
    auto* exitAnim = Spawn::create(
        EaseCubicActionIn::create(
            MoveTo::create(finishDuration, Vec2(kDiscardTargetX, kDiscardTargetY))),
        ScaleTo::create(finishDuration, 0.42f), FadeOut::create(finishDuration), nullptr);
    activeCardNode_->runAction(exitAnim);
}

void BattleScene::clearActiveCardVisual() {
    if (activeCardNode_ != nullptr) {
        activeCardNode_->removeFromParent();
        activeCardNode_ = nullptr;
    }
    activeCardName_.clear();
    activeSequenceId_ = 0;
}

void BattleScene::clearCenterQueueVisuals() {
    clearActiveCardVisual();
    for (auto& vis : queuedCardVisuals_) {
        if (vis.node != nullptr) {
            vis.node->removeFromParent();
        }
    }
    queuedCardVisuals_.clear();
    if (queueBannerRoot_ != nullptr) {
        queueBannerRoot_->setVisible(false);
    }
}

BattleScene::BattleAnimationSnapshot BattleScene::captureAnimationSnapshot() const {
    BattleAnimationSnapshot snap;
    if (engine_ == nullptr || !engine_->started()) {
        return snap;
    }
    const auto& state = engine_->state();
    snap.player = {state.player().id(),
                   state.player().hp(),
                   state.player().block(),
                   state.player().status(sbire::StatusType::Poison),
                   state.player().alive(),
                   sbire::IntentKind::Unknown};

    for (const auto& enemy : state.enemies()) {
        if (!enemy) {
            continue;
        }
        snap.enemies.push_back({enemy->id(),
                                enemy->hp(),
                                enemy->block(),
                                enemy->status(sbire::StatusType::Poison),
                                enemy->alive(),
                                enemy->intent().kind});
    }
    return snap;
}

void BattleScene::triggerCardResolveAnimations(const sbire::Card& card, const std::string& targetId,
                                               const BattleAnimationSnapshot& before) {
    if (boardView_ == nullptr || engine_ == nullptr) {
        return;
    }
    const auto& state = engine_->state();
    const std::string& playerId = state.player().id();
    const float animScale = sbireui::GameSettings::instance().battleAnimationScale();
    const float hitDelay = 0.07f * animScale;

    if (card.target() == sbire::TargetType::Enemy) {
        boardView_->playUnitLunge(playerId, targetId);
    } else if (card.target() == sbire::TargetType::AllEnemies) {
        boardView_->playUnitLungeToOpposite(playerId);
        boardView_->playUnitSpin(playerId, 2);
    } else {
        boardView_->playUnitSpin(playerId, 2);
        if (state.player().block() > before.player.block) {
            boardView_->playUnitBuff(playerId, Color3B(116, 186, 255));
        } else if (state.player().hp() > before.player.hp) {
            boardView_->playUnitBuff(playerId, Color3B(124, 232, 148));
        } else {
            boardView_->playUnitBuff(playerId, Color3B(252, 212, 118));
        }
    }

    const auto& enemies = state.enemies();
    for (std::size_t i = 0; i < enemies.size() && i < before.enemies.size(); ++i) {
        const auto& enemy = enemies[i];
        const auto& prev = before.enemies[i];
        if (!enemy || !prev.alive) {
            continue;
        }
        const bool tookDamage = (enemy->hp() < prev.hp) || (enemy->block() < prev.block);
        const bool gainedPoison = enemy->status(sbire::StatusType::Poison) > prev.poison;
        if (tookDamage) {
            boardView_->playUnitHit(enemy->id(), Color3B(255, 96, 88), hitDelay);
        } else if (gainedPoison) {
            boardView_->playUnitHit(enemy->id(), Color3B(156, 232, 98), hitDelay);
        } else if (enemy->id() == targetId && card.target() == sbire::TargetType::Enemy) {
            boardView_->playUnitHit(enemy->id(), Color3B(255, 224, 176), hitDelay);
        }
    }
}

void BattleScene::triggerEnemyTurnAnimations(const BattleAnimationSnapshot& before) {
    if (boardView_ == nullptr || engine_ == nullptr) {
        return;
    }
    const auto& state = engine_->state();
    const std::string& playerId = state.player().id();
    const float animScale = sbireui::GameSettings::instance().battleAnimationScale();

    float stagger = 0.0f;
    bool playerHitScheduled = false;

    const auto& enemies = state.enemies();
    for (std::size_t i = 0; i < before.enemies.size() && i < enemies.size(); ++i) {
        const auto& prev = before.enemies[i];
        const auto& curr = enemies[i];
        if (!prev.alive || !curr) {
            continue;
        }

        switch (prev.intentKind) {
            case sbire::IntentKind::Attack:
                boardView_->playUnitLunge(prev.id, playerId, stagger);
                boardView_->playUnitHit(playerId, Color3B(255, 96, 88), stagger + 0.07f * animScale);
                playerHitScheduled = true;
                break;
            case sbire::IntentKind::AttackDefend:
                boardView_->playUnitLunge(prev.id, playerId, stagger);
                boardView_->playUnitBuff(prev.id, Color3B(116, 186, 255), stagger);
                boardView_->playUnitHit(playerId, Color3B(255, 96, 88), stagger + 0.07f * animScale);
                playerHitScheduled = true;
                break;
            case sbire::IntentKind::Debuff:
                boardView_->playUnitSpin(prev.id, 2, stagger);
                boardView_->playUnitHit(playerId, Color3B(156, 232, 98),
                                        stagger + 0.07f * animScale);
                playerHitScheduled = true;
                break;
            case sbire::IntentKind::Defend:
                boardView_->playUnitSpin(prev.id, 2, stagger);
                boardView_->playUnitBuff(prev.id, Color3B(116, 186, 255), stagger);
                break;
            case sbire::IntentKind::Buff:
                boardView_->playUnitSpin(prev.id, 2, stagger);
                boardView_->playUnitBuff(prev.id, Color3B(252, 206, 98), stagger);
                break;
            case sbire::IntentKind::Heal:
                boardView_->playUnitSpin(prev.id, 2, stagger);
                boardView_->playUnitBuff(prev.id, Color3B(124, 232, 148), stagger);
                break;
            case sbire::IntentKind::Unknown:
                break;
        }

        if (prev.poison > 0 && curr->hp() < prev.hp) {
            boardView_->playUnitHit(prev.id, Color3B(156, 232, 98), stagger + 0.14f * animScale);
        }

        stagger += 0.12f * animScale;
    }

    if (!playerHitScheduled && before.player.poison > 0 && state.player().hp() < before.player.hp) {
        boardView_->playUnitHit(playerId, Color3B(156, 232, 98), 0.0f);
    }
}

void BattleScene::update(float dt) {
    if (engine_ == nullptr || !engine_->started()) {
        return;
    }

    // 钳制单帧步长，确保结算间隔均匀稳定、绝不因偶发单帧波动吞掉动画。
    const float safeDt = std::min(std::max(dt, 0.0f), 1.0f / 30.0f);

    // 将触摸回调里的点击延迟到帧循环开头处理，保持异步流畅选牌与点选目标。
    if (pendingClickCard_ != nullptr) {
        const sbire::Card* clicked = pendingClickCard_;
        pendingClickCard_ = nullptr;
        selectCardByPtr(clicked);
    }
    if (!pendingEnemyClickId_.empty()) {
        std::string enemyId = std::move(pendingEnemyClickId_);
        pendingEnemyClickId_.clear();
        onEnemyClicked(enemyId);
    }

    const float animScale = sbireui::GameSettings::instance().battleAnimationScale();
    const float flyInDuration = std::max(0.04f, kCardFlyInDuration * animScale);
    const float finishDuration = std::max(0.04f, kCardFinishDuration * animScale);

    if (visualState_ == ResolveVisualState::Finishing) {
        resolveTimer_ += safeDt;
        if (resolveTimer_ >= finishDuration) {
            clearActiveCardVisual();
            visualState_ = ResolveVisualState::Idle;
            resolveTimer_ = 0.0f;
            if (!transitioning_ && !engine_->finished() && engine_->hasPendingPlays()) {
                promoteFrontQueueVisual();
                visualState_ = ResolveVisualState::FlyingIn;
                refreshQueuePanel();
            } else {
                layoutCenterQueueVisuals(true);
                refreshQueuePanel();
            }
        }
        return;
    }

    if (transitioning_ || engine_->finished()) {
        return;
    }

    if (visualState_ == ResolveVisualState::FlyingIn) {
        resolveTimer_ += safeDt;
        if (resolveTimer_ >= flyInDuration) {
            const BattleAnimationSnapshot before = captureAnimationSnapshot();
            const auto step = engine_->resolveNextCard();
            if (step.battleEnded) {
                clearCenterQueueVisuals();
            }
            if (step.resolved && step.card) {
                sbireui::AudioService::instance().playCardSfx(*step.card);
                showHint("已结算「" + step.card->name() + "」");
                triggerCardResolveAnimations(*step.card, step.targetId, before);
            }
            refresh();
            checkOutcome();
            if (!step.battleEnded) {
                finishActiveCardVisual();
                visualState_ = ResolveVisualState::Finishing;
                resolveTimer_ = 0.0f;
            } else {
                visualState_ = ResolveVisualState::Idle;
                resolveTimer_ = 0.0f;
            }
        }
        return;
    }

    // Idle：从引擎待结算队列拉取下一张牌进入中央半透明激活槽，或在队列清空后执行挂起的结束回合。
    if (engine_->hasPendingPlays()) {
        promoteFrontQueueVisual();
        visualState_ = ResolveVisualState::FlyingIn;
        resolveTimer_ = 0.0f;
        refreshQueuePanel();
        return;
    }

    if (engine_->hasPendingEndTurn()) {
        const BattleAnimationSnapshot before = captureAnimationSnapshot();
        const auto step = engine_->resolveNextCard();
        if (step.endTurnExecuted) {
            showHint("敌人行动完毕");
            triggerEnemyTurnAnimations(before);
            refresh();
            checkOutcome();
        }
    }
}

void BattleScene::refresh() {
    const auto& state = engine_->state();

    refreshTopBar();
    refreshBoard();

    setLabelTextIfChanged(energyLabel_, "能量 " + std::to_string(state.energy()) + "/" +
                                            std::to_string(sbire::kEnergyPerTurn));
    setLabelTextIfChanged(pileLabel_, "抽牌堆 " + std::to_string(state.deck().drawPileSize()) +
                                          "   弃牌堆 " +
                                          std::to_string(state.deck().discardPileSize()));

    refreshLogLabel(false);
    syncCenterQueueVisuals(nullptr);
    refreshQueuePanel();
    refreshHand();
    updateSelectionUi();
    updateTargeting();

    if (endTurnItem_ != nullptr) {
        endTurnItem_->setEnabled(state.phase() == sbire::BattlePhase::PlayerTurn &&
                                 !transitioning_ && !engine_->hasPendingEndTurn());
    }

    if (state.phase() == sbire::BattlePhase::Victory) {
        setLabelTextIfChanged(hintLabel_, "战斗胜利！");
    } else if (state.phase() == sbire::BattlePhase::Defeat) {
        setLabelTextIfChanged(hintLabel_, "战斗失败……");
    }
}

void BattleScene::refreshLogLabel(bool force) {
    if (logLabel_ == nullptr || engine_ == nullptr) {
        return;
    }
    const auto& log = engine_->state().log();
    if (!force && (!drawerOpen_ || log.size() == lastRenderedLogSize_)) {
        return;
    }
    lastRenderedLogSize_ = log.size();

    const int start = log.size() > 14 ? static_cast<int>(log.size()) - 14 : 0;
    std::string logText;
    for (int i = start; i < static_cast<int>(log.size()); ++i) {
        if (!logText.empty()) {
            logText += "\n";
        }
        logText += "· " + log[static_cast<std::size_t>(i)];
    }
    setLabelTextIfChanged(logLabel_, logText.empty() ? "暂无战斗记录" : logText);
}

void BattleScene::refreshTopBar() {
    const auto& state = engine_->state();

    setLabelTextIfChanged(titleLabel_, session_->encounter().name + " · 第 " +
                                           std::to_string(state.turn()) + " 回合");

    setLabelTextIfChanged(playerNameLabel_, state.playerName());
    setLabelTextIfChanged(playerHpLabel_, "HP " + std::to_string(state.player().hp()) + "/" +
                                              std::to_string(state.player().maxHp()));
    playerHpBar_->setRatio(state.player().maxHp() > 0
                               ? static_cast<float>(state.player().hp()) /
                                     static_cast<float>(state.player().maxHp())
                               : 0.0f);

    const int block = state.player().block();
    const int poison = state.player().status(sbire::StatusType::Poison);
    const Color4B statusColor =
        poison > 0 ? sbireui::kPoison : (block > 0 ? sbireui::kBlock : sbireui::kMuted);
    setLabelIfChanged(playerStatusLabel_,
                      "护盾 " + std::to_string(block) + "   中毒 " + std::to_string(poison),
                      statusColor);

    std::string relicText = "遗物：";
    if (state.relics().empty()) {
        relicText += "无";
    } else {
        for (std::size_t i = 0; i < state.relics().size(); ++i) {
            if (i > 0) {
                relicText += "、";
            }
            relicText += state.relics()[i] ? state.relics()[i]->name() : "?";
        }
    }
    setLabelTextIfChanged(relicLabel_, relicText);
}

void BattleScene::refreshBoard() {
    if (boardView_ == nullptr || engine_ == nullptr) {
        return;
    }

    const auto& state = engine_->state();
    auto& packs = sbireui::ResourcePackManager::instance();

    std::vector<sbireui::AllyUnitData> allies;
    sbireui::AllyUnitData player;
    player.id = state.player().id();
    player.name = state.playerName();
    player.character = state.character();
    player.isPrimary = true;
    player.hp = state.player().hp();
    player.maxHp = state.player().maxHp();
    player.block = state.player().block();
    player.poison = state.player().status(sbire::StatusType::Poison);
    player.strength = state.player().status(sbire::StatusType::Strength);
    player.alive = state.player().alive();
    allies.push_back(std::move(player));

    std::vector<sbireui::EnemyUnitData> enemies;
    enemies.reserve(state.enemies().size());
    for (const auto& enemy : state.enemies()) {
        if (!enemy) {
            continue;
        }
        sbireui::EnemyUnitData data;
        data.id = enemy->id();
        data.templateId = enemy->templateId();
        data.name = enemy->name();
        data.hp = enemy->hp();
        data.maxHp = enemy->maxHp();
        data.block = enemy->block();
        data.poison = enemy->status(sbire::StatusType::Poison);
        data.strength = enemy->status(sbire::StatusType::Strength);
        data.alive = enemy->alive();
        data.intentKind = enemy->intent().kind;
        data.intentText = enemy->alive()
                              ? enemy->intent().describe(enemy->status(sbire::StatusType::Strength))
                              : "已倒下";
        data.isBoss = session_->encounter().boss || enemy->maxHp() >= 100;
        data.resolvedImagePath = packs.resolveEnemyImage(*enemy);
        enemies.push_back(std::move(data));
    }

    boardView_->syncUnits(allies, enemies, boardLayoutSeed_);
}

void BattleScene::refreshQueuePanel() {
    if (engine_ == nullptr) {
        return;
    }

    refreshDrawerButton();
    if (!drawerOpen_ || queueStatusLabel_ == nullptr) {
        return;
    }

    const auto& entries = engine_->playQueue().entries();
    const bool animating = visualState_ != ResolveVisualState::Idle;
    const bool hasPendingEnd = engine_->hasPendingEndTurn();

    if (!animating && entries.empty() && !hasPendingEnd) {
        setLabelIfChanged(queueStatusLabel_,
                          "空闲（选中手牌并确认即可加入队列，按先入先出依次结算）",
                          sbireui::kMuted);
        return;
    }

    std::string text;
    if (animating && !activeCardName_.empty()) {
        text += "正在结算：「" + activeCardName_ + "」";
    } else if (!entries.empty() && entries.front().card != nullptr) {
        text += "准备结算：「" + entries.front().card->name() + "」";
    } else if (hasPendingEnd) {
        text += "准备执行：结束回合";
    }

    const std::size_t waitStart =
        (visualState_ == ResolveVisualState::FlyingIn && !entries.empty()) ? 1 : 0;
    const std::size_t waitingCount = entries.size() > waitStart ? entries.size() - waitStart : 0;

    text += "\n排队等待（" + std::to_string(waitingCount) + " 张）：";
    if (waitingCount == 0) {
        text += "无";
    } else {
        for (std::size_t i = waitStart; i < entries.size(); ++i) {
            if (i > waitStart) {
                text += " → ";
            }
            text += entries[i].card ? entries[i].card->name() : "?";
        }
    }

    if (hasPendingEnd) {
        text += "\n队列末尾：结算完毕后自动结束回合";
    }

    setLabelIfChanged(queueStatusLabel_, text, sbireui::kText);
}

void BattleScene::refreshDrawerButton() {
    if (drawerToggleLabel_ == nullptr || engine_ == nullptr) {
        return;
    }

    const std::size_t queueCount = engine_->playQueue().size();
    const bool animating = visualState_ != ResolveVisualState::Idle;
    const bool hasPendingEnd = engine_->hasPendingEndTurn();
    const std::size_t activeCount =
        queueCount + ((visualState_ == ResolveVisualState::Finishing) ? 1u : 0u);
    const bool busy = animating || activeCount > 0 || hasPendingEnd;

    const std::string arrow = drawerOpen_ ? "▸ " : "◂ ";
    std::string label;
    if (activeCount > 0 && hasPendingEnd) {
        label = arrow + "队列(" + std::to_string(activeCount) + "·待结) · 日志";
    } else if (activeCount > 0) {
        label = arrow + "队列(" + std::to_string(activeCount) + ") · 日志";
    } else if (hasPendingEnd) {
        label = arrow + "队列(待结束) · 日志";
    } else {
        label = drawerOpen_ ? "▸ 收起队列 · 日志" : "◂ 队列 · 日志";
    }

    setLabelIfChanged(drawerToggleLabel_, label, busy ? sbireui::kAccent : sbireui::kText);

    if (busy) {
        if (drawerToggleBorder_ != nullptr) {
            drawerToggleBorder_->setColor(
                Color3B(sbireui::kAccent.r, sbireui::kAccent.g, sbireui::kAccent.b));
        }
        if (drawerToggleBg_ != nullptr) {
            drawerToggleBg_->setColor(Color3B(58, 44, 34));
        }
    } else if (drawerOpen_) {
        if (drawerToggleBorder_ != nullptr) {
            drawerToggleBorder_->setColor(
                Color3B(sbireui::kBlock.r, sbireui::kBlock.g, sbireui::kBlock.b));
        }
        if (drawerToggleBg_ != nullptr) {
            drawerToggleBg_->setColor(Color3B(46, 42, 64));
        }
    } else {
        if (drawerToggleBorder_ != nullptr) {
            drawerToggleBorder_->setColor(Color3B(94, 84, 114));
        }
        if (drawerToggleBg_ != nullptr) {
            drawerToggleBg_->setColor(Color3B(40, 34, 54));
        }
    }
}

int BattleScene::findHandIndexByCard(const sbire::Card* card) const {
    if (card == nullptr || engine_ == nullptr) {
        return -1;
    }
    const auto& hand = engine_->state().deck().hand();
    for (int i = 0; i < static_cast<int>(hand.size()); ++i) {
        if (hand[static_cast<std::size_t>(i)].get() == card) {
            return i;
        }
    }
    return -1;
}

void BattleScene::refreshHand() {
    const auto& state = engine_->state();
    const auto& hand = state.deck().hand();
    const int count = static_cast<int>(hand.size());
    const bool canQueue = state.phase() == sbire::BattlePhase::PlayerTurn && !transitioning_ &&
                          !engine_->hasPendingEndTurn();

    // 同步选中牌索引（即使抽牌或前一张牌出队导致手牌顺序变化，也稳稳保留当前选中牌）
    if (selectedCardPtr_ != nullptr) {
        selectedCardIndex_ = findHandIndexByCard(selectedCardPtr_);
        if (selectedCardIndex_ < 0) {
            selectedCardPtr_ = nullptr;
        }
    } else {
        selectedCardIndex_ = -1;
    }

    std::unordered_set<const sbire::Card*> liveCards;
    liveCards.reserve(hand.size());
    for (const auto& card : hand) {
        if (card) {
            liveCards.insert(card.get());
        }
    }

    // 仅销毁已经离开手牌的控件；仍在手牌中的 CardWidget 原地复用，绝不在异步结算瞬间吞掉点击！
    for (auto it = handWidgets_.begin(); it != handWidgets_.end();) {
        if (liveCards.find(it->first) == liveCards.end()) {
            if (it->second != nullptr) {
                it->second->removeFromParent();
            }
            it = handWidgets_.erase(it);
        } else {
            ++it;
        }
    }

    for (int i = 0; i < count; ++i) {
        const auto& card = hand[static_cast<std::size_t>(i)];
        if (!card) {
            continue;
        }
        const sbire::Card* cardPtr = card.get();
        const bool playable = canQueue && state.energy() >= card->cost();
        const bool isSelected = (cardPtr == selectedCardPtr_);
        const Vec2 targetPos = calcHandCardPosition(i, count, isSelected);

        auto found = handWidgets_.find(cardPtr);
        sbireui::CardWidget* widget = nullptr;
        if (found == handWidgets_.end() || found->second == nullptr) {
            widget = sbireui::CardWidget::create(
                *card, playable, [this, cardPtr]() { onCardClicked(cardPtr); });
            if (widget == nullptr) {
                continue;
            }
            widget->setPosition(targetPos);
            handLayer_->addChild(widget, isSelected ? 100 : i);
            handWidgets_[cardPtr] = widget;
        } else {
            widget = found->second;
            widget->setPlayable(playable);
            widget->setPosition(targetPos);
            widget->setLocalZOrder(isSelected ? 100 : i);
        }
        widget->setSelected(isSelected);
    }
}

void BattleScene::refreshHandSelectionVisuals() {
    const auto& hand = engine_->state().deck().hand();
    const int count = static_cast<int>(hand.size());
    for (int i = 0; i < count; ++i) {
        const auto& card = hand[static_cast<std::size_t>(i)];
        if (!card) {
            continue;
        }
        const auto it = handWidgets_.find(card.get());
        if (it == handWidgets_.end() || it->second == nullptr) {
            continue;
        }
        const bool isSelected = (card.get() == selectedCardPtr_);
        it->second->setSelected(isSelected);
        it->second->setPosition(calcHandCardPosition(i, count, isSelected));
        it->second->setLocalZOrder(isSelected ? 100 : i);
    }
}

void BattleScene::onCardClicked(const sbire::Card* card) {
    if (transitioning_ || card == nullptr) {
        return;
    }
    pendingClickCard_ = card;
}

void BattleScene::selectCardByPtr(const sbire::Card* cardPtr) {
    if (transitioning_ || engine_->state().phase() != sbire::BattlePhase::PlayerTurn ||
        engine_->hasPendingEndTurn()) {
        return;
    }

    const int index = findHandIndexByCard(cardPtr);
    if (index < 0) {
        return;
    }

    if (selectedCardPtr_ == cardPtr) {
        selectedCardPtr_ = nullptr;
        selectedCardIndex_ = -1;
        showHint("已取消选择");
        refreshHandSelectionVisuals();
        updateSelectionUi();
        updateTargeting();
        return;
    }

    const auto& card = engine_->state().deck().hand()[static_cast<std::size_t>(index)];
    if (!card || engine_->state().energy() < card->cost()) {
        showHint("能量不足，无法选择这张牌");
        return;
    }

    selectedCardPtr_ = cardPtr;
    selectedCardIndex_ = index;
    if (card->target() == sbire::TargetType::Enemy) {
        showHint("已选中「" + card->name() + "」；点击敌方棋子选择目标");
    } else {
        showHint("已选中「" + card->name() + "」：" + card->description() +
                 "；点击「打出选中」确认");
    }
    // 选牌时仅原地更新手牌高亮、按钮与敌方目标环，零重建、零 GDI 刷屏！
    refreshHandSelectionVisuals();
    updateSelectionUi();
    updateTargeting();
}

bool BattleScene::selectedCardNeedsTarget() const {
    if (selectedCardPtr_ == nullptr || selectedCardIndex_ < 0) {
        return false;
    }
    const auto& hand = engine_->state().deck().hand();
    if (selectedCardIndex_ >= static_cast<int>(hand.size())) {
        return false;
    }
    const auto& card = hand[static_cast<std::size_t>(selectedCardIndex_)];
    return card && card->target() == sbire::TargetType::Enemy;
}

void BattleScene::onPlaySelected(Ref* /*sender*/) {
    if (transitioning_ || selectedCardPtr_ == nullptr || engine_->hasPendingEndTurn()) {
        return;
    }

    if (selectedCardNeedsTarget()) {
        if (engine_->state().aliveEnemies().empty()) {
            showHint("没有可攻击的敌人");
        } else {
            showHint("请点击敌方棋子选择目标");
        }
        return;
    }

    playSelectedCard({});
}

void BattleScene::playSelectedCard(const std::string& targetId) {
    if (transitioning_ || selectedCardPtr_ == nullptr || engine_->hasPendingEndTurn()) {
        return;
    }

    const sbire::Card* playedCardPtr = selectedCardPtr_;
    const int handIndex = findHandIndexByCard(playedCardPtr);
    if (handIndex < 0) {
        clearSelection();
        return;
    }

    const int handCount = engine_->state().deck().handSize();
    const Vec2 startPos = calcHandCardPosition(handIndex, handCount, true);

    const auto result = engine_->playCard(handIndex, targetId);
    if (!result.ok) {
        showHint("无法出牌：" + result.reason);
        return;
    }

    // 直接将刚打出的手牌 CardWidget 从 handLayer_ 转移到 resolveLayer_，
    // 零新控件创建、零 Windows GDI 字体纹理重绘，彻底消除出牌卡顿。
    Node* recycledNode = nullptr;
    const auto handIt = handWidgets_.find(playedCardPtr);
    if (handIt != handWidgets_.end() && handIt->second != nullptr) {
        sbireui::CardWidget* widget = handIt->second;
        handWidgets_.erase(handIt);
        widget->retain();
        Director::getInstance()->getEventDispatcher()->removeEventListenersForTarget(widget);
        widget->setOnClick(nullptr);
        widget->setSelected(false);
        widget->setPlayable(true);
        widget->removeFromParentAndCleanup(false);
        widget->setCascadeOpacityEnabled(true);
        widget->setOpacity(152);
        recycledNode = widget;
    }

    clearSelection();
    syncCenterQueueVisuals(&startPos, recycledNode);
    showHint("已加入结算队列（待结算 " + std::to_string(engine_->playQueue().size()) + " 张）");
    refresh();
}

void BattleScene::onEnemyClicked(const std::string& enemyId) {
    if (transitioning_ || selectedCardPtr_ == nullptr || !selectedCardNeedsTarget() ||
        engine_->hasPendingEndTurn()) {
        return;
    }

    const sbire::Enemy* target = engine_->state().enemy(enemyId);
    if (target == nullptr || !target->alive()) {
        return;
    }

    playSelectedCard(enemyId);
}

void BattleScene::updateSelectionUi() {
    const auto& state = engine_->state();
    const auto& hand = state.deck().hand();

    selectedCardIndex_ = findHandIndexByCard(selectedCardPtr_);
    if (selectedCardIndex_ < 0) {
        selectedCardPtr_ = nullptr;
    }

    bool canPlaySelected = false;
    if (selectedCardIndex_ >= 0 && !transitioning_ &&
        state.phase() == sbire::BattlePhase::PlayerTurn && !engine_->hasPendingEndTurn()) {
        const auto& card = hand[static_cast<std::size_t>(selectedCardIndex_)];
        const bool needsTarget = card && card->target() == sbire::TargetType::Enemy;
        canPlaySelected = card && !needsTarget && state.energy() >= card->cost();
    }

    if (playSelectedItem_ != nullptr) {
        playSelectedItem_->setEnabled(canPlaySelected);
    }
}

void BattleScene::updateTargeting() {
    if (boardView_ == nullptr) {
        return;
    }
    const bool targeting = selectedCardPtr_ != nullptr && selectedCardNeedsTarget() &&
                           !transitioning_ && !engine_->hasPendingEndTurn();
    boardView_->setEnemyTargeting(targeting);
}

void BattleScene::clearSelection() {
    selectedCardPtr_ = nullptr;
    selectedCardIndex_ = -1;
    refreshHandSelectionVisuals();
    updateTargeting();
    updateSelectionUi();
}

void BattleScene::onEndTurn(Ref* /*sender*/) {
    if (transitioning_) {
        return;
    }

    clearSelection();

    const BattleAnimationSnapshot before = captureAnimationSnapshot();
    const auto result = engine_->endTurn();
    if (!result.ok) {
        showHint("无法结束回合：" + result.reason);
        return;
    }

    if (engine_->hasPendingEndTurn()) {
        showHint("已排队：待剩余卡牌结算后结束回合");
    } else {
        showHint("敌人行动完毕");
        triggerEnemyTurnAnimations(before);
    }
    refresh();
    checkOutcome();
}

// 出牌和结束回合都可能触发检查。会话只接受一次结算，场景只安排一次转场。
void BattleScene::checkOutcome() {
    if (transitioning_ || !session_->settleBattle()) {
        return;
    }

    transitioning_ = true;
    pendingClickCard_ = nullptr;
    pendingEnemyClickId_.clear();
    clearCenterQueueVisuals();
    clearSelection();
    refresh();
    // 结算后按整局阶段安排转场，旧引擎保留给退场动画读取。
    if (session_->phase() != sbire::RunPhase::Defeat) {
        hintLabel_->setString("战斗胜利！");
        scheduleOnce(CC_CALLBACK_1(BattleScene::onVictoryTransition, this), 0.9f, "victory");
    } else {
        hintLabel_->setString("战斗失败……");
        scheduleOnce(CC_CALLBACK_1(BattleScene::onDefeatTransition, this), 1.0f, "defeat");
    }
}

// 胜利场景切换：首领 -> ResultScene(true)，普通/精英 -> RewardScene。
void BattleScene::onVictoryTransition(float /*dt*/) {
    if (session_->phase() == sbire::RunPhase::Victory) {
        Director::getInstance()->replaceScene(ResultScene::createScene(true));
    } else {
        Director::getInstance()->replaceScene(RewardScene::createScene());
    }
}

// 失败场景切换：ResultScene(false)。
void BattleScene::onDefeatTransition(float /*dt*/) {
    Director::getInstance()->replaceScene(ResultScene::createScene(false));
}

void BattleScene::showHint(const std::string& text) {
    hintLabel_->setString(text);
}

// 主动退出战斗：回主菜单（放弃本局）。
void BattleScene::onBack(Ref* /*sender*/) {
    Director::getInstance()->replaceScene(MainMenuScene::createScene());
}
