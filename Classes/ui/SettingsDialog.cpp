#include "ui/SettingsDialog.h"

#include <cmath>
#include <new>
#include <string>
#include <utility>

#include "core/Card.h"
#include "core/CardFactory.h"
#include "services/AudioService.h"
#include "services/GameSettings.h"
#include "services/ResourcePackManager.h"
#include "ui/CardWidget.h"
#include "ui/CheckBoxWidget.h"
#include "ui/SliderWidget.h"
#include "ui/Theme.h"

namespace sbireui {
namespace {

constexpr float kDialogWidth = 860.0f;
constexpr float kDialogHeight = 528.0f;
constexpr float kHeaderHeight = 56.0f;
constexpr float kFooterHeight = 58.0f;

std::string formatPercent(float value) {
    const int percent = static_cast<int>(std::lround(value * 100.0f));
    return std::to_string(percent) + "%";
}

}  // namespace

SettingsDialog* SettingsDialog::create(CloseCallback onClose) {
    auto* dialog = new (std::nothrow) SettingsDialog();
    if (dialog && dialog->initWith(std::move(onClose))) {
        dialog->autorelease();
        return dialog;
    }
    CC_SAFE_DELETE(dialog);
    return nullptr;
}

bool SettingsDialog::initWith(CloseCallback onClose) {
    if (!cocos2d::Node::init()) {
        return false;
    }

    onClose_ = std::move(onClose);
    previewCardIds_ = {"strike", "defend", "ember_strike", "poison",
                       "detonate", "heavy_strike", "ember_veil", "quick_step",
                       "spark", "flurry", "shield_bash", "lantern_flare",
                       "dance_step", "finisher"};
    previewCardIndex_ = 0;

    setContentSize(cocos2d::Size(kWidth, kHeight));
    setPosition(cocos2d::Vec2::ZERO);

    // 刷新纹理包列表，确保新放入 Resources/packs/ 的包立即可选。
    ResourcePackManager::instance().refreshPacks();

    // 全屏中性灰变暗遮罩：使下层主菜单/场景整体变灰，并吞噬一切下层触摸事件。
    auto* grayBackdrop =
        cocos2d::LayerColor::create(cocos2d::Color4B(56, 56, 60, 195), kWidth, kHeight);
    grayBackdrop->setPosition(cocos2d::Vec2::ZERO);
    addChild(grayBackdrop, 0);

    auto* swallowListener = cocos2d::EventListenerTouchOneByOne::create();
    swallowListener->setSwallowTouches(true);
    swallowListener->onTouchBegan = [](cocos2d::Touch*, cocos2d::Event*) { return true; };
    cocos2d::Director::getInstance()->getEventDispatcher()->addEventListenerWithSceneGraphPriority(
        swallowListener, grayBackdrop);

    // 弹窗容器（完全不透明，alpha = 255）。
    auto* panel = cocos2d::Node::create();
    panel->setContentSize(cocos2d::Size(kDialogWidth, kDialogHeight));
    panel->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
    panel->setPosition(cocos2d::Vec2(kWidth * 0.5f, kHeight * 0.5f));
    addChild(panel, 1);

    auto* outerBorder =
        cocos2d::LayerColor::create(cocos2d::Color4B(118, 106, 138, 255), kDialogWidth + 6.0f,
                                    kDialogHeight + 6.0f);
    outerBorder->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    outerBorder->setPosition(cocos2d::Vec2(-3.0f, -3.0f));
    panel->addChild(outerBorder, 0);

    auto* solidBody =
        cocos2d::LayerColor::create(cocos2d::Color4B(34, 30, 44, 255), kDialogWidth, kDialogHeight);
    solidBody->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    panel->addChild(solidBody, 1);

    // 顶部标题栏（不透明深色条）。
    auto* headerBar =
        cocos2d::LayerColor::create(cocos2d::Color4B(46, 40, 60, 255), kDialogWidth, kHeaderHeight);
    headerBar->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    headerBar->setPosition(cocos2d::Vec2(0.0f, kDialogHeight - kHeaderHeight));
    panel->addChild(headerBar, 2);

    auto* title = makeLabel("游戏设置", 26, kAccent);
    title->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
    title->setPosition(cocos2d::Vec2(28.0f, kDialogHeight - kHeaderHeight * 0.5f));
    panel->addChild(title, 3);

    auto* headerMenu = cocos2d::Menu::create();
    headerMenu->setPosition(cocos2d::Vec2::ZERO);
    panel->addChild(headerMenu, 3);

    auto* closeIcon = makeButton("×", 28, [this](cocos2d::Ref*) { close(); }, kMuted);
    closeIcon->setPosition(
        cocos2d::Vec2(kDialogWidth - 32.0f, kDialogHeight - kHeaderHeight * 0.5f));
    headerMenu->addChild(closeIcon);

    // 左右分栏分割线。
    auto* divider = cocos2d::LayerColor::create(cocos2d::Color4B(68, 60, 84, 255), 2.0f,
                                                kDialogHeight - kHeaderHeight - kFooterHeight -
                                                    24.0f);
    divider->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    divider->setPosition(cocos2d::Vec2(506.0f, kFooterHeight + 12.0f));
    panel->addChild(divider, 2);

    buildLeftColumn(panel);
    buildRightColumn(panel);
    buildFooter(panel);

    // 支持按 ESC 快捷关闭设置弹窗。
    auto* keyListener = cocos2d::EventListenerKeyboard::create();
    keyListener->onKeyReleased = [this](cocos2d::EventKeyboard::KeyCode code, cocos2d::Event*) {
        if (code == cocos2d::EventKeyboard::KeyCode::KEY_ESCAPE) {
            close();
        }
    };
    cocos2d::Director::getInstance()->getEventDispatcher()->addEventListenerWithSceneGraphPriority(
        keyListener, this);

    syncControlsFromSettings();
    refreshPackPreview();
    return true;
}

void SettingsDialog::buildLeftColumn(cocos2d::Node* panel) {
    const float leftX = 32.0f;
    const float sliderX = 140.0f;
    const float sliderW = 264.0f;
    const float valueX = 422.0f;

    auto* audioTitle = makeLabel("音频设置", 19, kAccent);
    audioTitle->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
    audioTitle->setPosition(cocos2d::Vec2(leftX, 434.0f));
    panel->addChild(audioTitle, 3);

    muteCheck_ = CheckBoxWidget::create("全部静音", false, [this](bool checked) {
        GameSettings::instance().setMuted(checked);
        AudioService::instance().applySettings();
        syncControlsFromSettings();
    });
    muteCheck_->setPosition(cocos2d::Vec2(leftX, 392.0f));
    panel->addChild(muteCheck_, 3);

    auto addSliderRow = [panel, leftX, sliderX, sliderW, valueX](
                            const std::string& labelText, float y, SliderWidget*& outSlider,
                            cocos2d::Label*& outValue, SliderWidget::Callback onChanged,
                            SliderWidget::Callback onReleased = nullptr) {
        auto* rowLabel = makeLabel(labelText, 16, kText);
        rowLabel->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
        rowLabel->setPosition(cocos2d::Vec2(leftX, y));
        panel->addChild(rowLabel, 3);

        outSlider =
            SliderWidget::create(sliderW, 0.8f, std::move(onChanged), std::move(onReleased));
        outSlider->setPosition(cocos2d::Vec2(sliderX, y));
        panel->addChild(outSlider, 3);

        outValue = makeLabel("80%", 15, kMuted);
        outValue->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
        outValue->setPosition(cocos2d::Vec2(valueX, y));
        panel->addChild(outValue, 3);
    };

    addSliderRow(
        "主音量", 344.0f, masterSlider_, masterValueLabel_,
        [this](float value) {
            GameSettings::instance().setMasterVolume(value);
            AudioService::instance().applySettings();
            if (masterValueLabel_ != nullptr) {
                masterValueLabel_->setString(formatPercent(value));
            }
        },
        [this](float) { playPreviewSfx(); });

    addSliderRow(
        "音效音量", 296.0f, sfxSlider_, sfxValueLabel_,
        [this](float value) {
            GameSettings::instance().setSfxVolume(value);
            if (sfxValueLabel_ != nullptr) {
                sfxValueLabel_->setString(formatPercent(value));
            }
        },
        [this](float) { playPreviewSfx(); });

    addSliderRow("背景音乐", 248.0f, bgmSlider_, bgmValueLabel_, [this](float value) {
        GameSettings::instance().setBgmVolume(value);
        AudioService::instance().applySettings();
        if (bgmValueLabel_ != nullptr) {
            bgmValueLabel_->setString(formatPercent(value));
        }
    });

    auto* generalTitle = makeLabel("常规选项", 19, kAccent);
    generalTitle->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
    generalTitle->setPosition(cocos2d::Vec2(leftX, 192.0f));
    panel->addChild(generalTitle, 3);

    fastAnimCheck_ = CheckBoxWidget::create("快速战斗动画（加快出牌与结算节奏）", false,
                                            [](bool checked) {
                                                GameSettings::instance().setFastAnimation(checked);
                                            });
    fastAnimCheck_->setPosition(cocos2d::Vec2(leftX, 148.0f));
    panel->addChild(fastAnimCheck_, 3);

    statsCheck_ = CheckBoxWidget::create("显示性能统计（FPS / 渲染信息）", false, [](bool checked) {
        GameSettings::instance().setShowDisplayStats(checked);
        cocos2d::Director::getInstance()->setDisplayStats(checked);
    });
    statsCheck_->setPosition(cocos2d::Vec2(leftX, 104.0f));
    panel->addChild(statsCheck_, 3);
}

void SettingsDialog::buildRightColumn(cocos2d::Node* panel) {
    const float centerX = 684.0f;

    auto* packTitle = makeLabel("纹理包与资源预览", 19, kAccent);
    packTitle->setPosition(cocos2d::Vec2(centerX, 434.0f));
    panel->addChild(packTitle, 3);

    // 纹理包选择器底框。
    auto* selectorBox =
        cocos2d::LayerColor::create(cocos2d::Color4B(24, 21, 32, 255), 300.0f, 38.0f);
    selectorBox->setIgnoreAnchorPointForPosition(false);
    selectorBox->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
    selectorBox->setPosition(cocos2d::Vec2(centerX, 388.0f));
    panel->addChild(selectorBox, 2);

    packNameLabel_ = makeLabel("", 16, kText);
    packNameLabel_->setPosition(cocos2d::Vec2(centerX, 388.0f));
    panel->addChild(packNameLabel_, 3);

    auto* rightMenu = cocos2d::Menu::create();
    rightMenu->setPosition(cocos2d::Vec2::ZERO);
    panel->addChild(rightMenu, 4);

    auto* prevPackItem = makeButton("◀", 20, [this](cocos2d::Ref*) { shiftPack(-1); }, kAccent);
    prevPackItem->setPosition(cocos2d::Vec2(centerX - 126.0f, 388.0f));
    rightMenu->addChild(prevPackItem);

    auto* nextPackItem = makeButton("▶", 20, [this](cocos2d::Ref*) { shiftPack(1); }, kAccent);
    nextPackItem->setPosition(cocos2d::Vec2(centerX + 126.0f, 388.0f));
    rightMenu->addChild(nextPackItem);

    packDescLabel_ = makeWrappedLabel("", 13, 300.0f, kMuted);
    packDescLabel_->setAlignment(cocos2d::TextHAlignment::CENTER);
    packDescLabel_->setPosition(cocos2d::Vec2(centerX, 344.0f));
    panel->addChild(packDescLabel_, 3);

    previewAnchor_ = cocos2d::Node::create();
    previewAnchor_->setPosition(cocos2d::Vec2(centerX, 216.0f));
    panel->addChild(previewAnchor_, 3);

    previewHintLabel_ = makeLabel("", 12, kMuted);
    previewHintLabel_->setPosition(cocos2d::Vec2(centerX, 114.0f));
    panel->addChild(previewHintLabel_, 3);

    auto* nextCardItem =
        makeButton("换一张预览", 15, [this](cocos2d::Ref*) { nextPreviewCard(); }, kBlock);
    nextCardItem->setPosition(cocos2d::Vec2(centerX - 66.0f, 86.0f));
    rightMenu->addChild(nextCardItem);

    auto* testSfxItem =
        makeButton("试听卡牌音效", 15, [this](cocos2d::Ref*) { playPreviewSfx(); }, kAccent);
    testSfxItem->setPosition(cocos2d::Vec2(centerX + 66.0f, 86.0f));
    rightMenu->addChild(testSfxItem);
}

void SettingsDialog::buildFooter(cocos2d::Node* panel) {
    auto* footerBar =
        cocos2d::LayerColor::create(cocos2d::Color4B(28, 24, 38, 255), kDialogWidth, kFooterHeight);
    footerBar->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    footerBar->setPosition(cocos2d::Vec2(0.0f, 0.0f));
    panel->addChild(footerBar, 2);

    auto* footerMenu = cocos2d::Menu::create();
    footerMenu->setPosition(cocos2d::Vec2::ZERO);
    panel->addChild(footerMenu, 3);

    auto* resetItem =
        makeButton("恢复默认", 18, [this](cocos2d::Ref*) { resetDefaults(); }, kMuted);
    resetItem->setPosition(cocos2d::Vec2(88.0f, kFooterHeight * 0.5f));
    footerMenu->addChild(resetItem);

    auto* doneItem = makeButton("完成并返回", 20, [this](cocos2d::Ref*) { close(); }, kAccent);
    doneItem->setPosition(cocos2d::Vec2(kDialogWidth - 96.0f, kFooterHeight * 0.5f));
    footerMenu->addChild(doneItem);
}

void SettingsDialog::syncControlsFromSettings() {
    const auto& settings = GameSettings::instance();
    const bool audioActive = !settings.muted();

    if (muteCheck_ != nullptr) {
        muteCheck_->setChecked(settings.muted(), false);
    }
    if (masterSlider_ != nullptr) {
        masterSlider_->setValue(settings.masterVolume(), false);
        masterSlider_->setEnabled(audioActive);
    }
    if (sfxSlider_ != nullptr) {
        sfxSlider_->setValue(settings.sfxVolume(), false);
        sfxSlider_->setEnabled(audioActive);
    }
    if (bgmSlider_ != nullptr) {
        bgmSlider_->setValue(settings.bgmVolume(), false);
        bgmSlider_->setEnabled(audioActive);
    }
    if (masterValueLabel_ != nullptr) {
        masterValueLabel_->setString(formatPercent(settings.masterVolume()));
    }
    if (sfxValueLabel_ != nullptr) {
        sfxValueLabel_->setString(formatPercent(settings.sfxVolume()));
    }
    if (bgmValueLabel_ != nullptr) {
        bgmValueLabel_->setString(formatPercent(settings.bgmVolume()));
    }
    if (fastAnimCheck_ != nullptr) {
        fastAnimCheck_->setChecked(settings.fastAnimation(), false);
    }
    if (statsCheck_ != nullptr) {
        statsCheck_->setChecked(settings.showDisplayStats(), false);
    }
}

void SettingsDialog::refreshPackPreview() {
    const auto& packManager = ResourcePackManager::instance();
    const auto& info = packManager.activePackInfo();

    if (packNameLabel_ != nullptr) {
        packNameLabel_->setString(info.displayName);
    }
    if (packDescLabel_ != nullptr) {
        packDescLabel_->setString(info.description);
    }

    if (previewAnchor_ == nullptr || previewCardIds_.empty()) {
        return;
    }
    previewAnchor_->removeAllChildren();

    const std::string& cardId = previewCardIds_[previewCardIndex_ % previewCardIds_.size()];
    auto card = sbire::createCard(cardId);
    if (!card) {
        return;
    }

    auto* widget = CardWidget::create(*card, true, nullptr);
    if (widget != nullptr) {
        cocos2d::Director::getInstance()->getEventDispatcher()->removeEventListenersForTarget(
            widget);
        widget->setScale(1.06f);
        previewAnchor_->addChild(widget);
    }

    if (previewHintLabel_ != nullptr) {
        previewHintLabel_->setString("当前预览：" + card->name() + "（" + info.id + "）");
    }
}

void SettingsDialog::shiftPack(int delta) {
    auto& manager = ResourcePackManager::instance();
    const auto& packs = manager.packs();
    if (packs.size() <= 1) {
        return;
    }

    std::size_t currentIndex = 0;
    for (std::size_t i = 0; i < packs.size(); ++i) {
        if (packs[i].id == manager.activePackId()) {
            currentIndex = i;
            break;
        }
    }

    const int count = static_cast<int>(packs.size());
    const int nextIndex = (static_cast<int>(currentIndex) + delta % count + count) % count;
    if (manager.setActivePack(packs[static_cast<std::size_t>(nextIndex)].id)) {
        AudioService::instance().uncacheAll();
        refreshPackPreview();
        playPreviewSfx();
    }
}

void SettingsDialog::nextPreviewCard() {
    if (previewCardIds_.empty()) {
        return;
    }
    previewCardIndex_ = (previewCardIndex_ + 1) % previewCardIds_.size();
    refreshPackPreview();
}

void SettingsDialog::playPreviewSfx() {
    if (previewCardIds_.empty()) {
        return;
    }
    const std::string& cardId = previewCardIds_[previewCardIndex_ % previewCardIds_.size()];
    if (auto card = sbire::createCard(cardId)) {
        AudioService::instance().playCardSfx(*card);
    }
}

void SettingsDialog::resetDefaults() {
    GameSettings::instance().resetToDefaults();
    ResourcePackManager::instance().setActivePack(GameSettings::instance().texturePack());
    AudioService::instance().uncacheAll();
    AudioService::instance().applySettings();
    cocos2d::Director::getInstance()->setDisplayStats(GameSettings::instance().showDisplayStats());
    syncControlsFromSettings();
    refreshPackPreview();
}

void SettingsDialog::close() {
    if (closing_) {
        return;
    }
    closing_ = true;
    retain();
    auto callback = std::move(onClose_);
    removeFromParent();
    if (callback) {
        callback();
    }
    autorelease();
}

}  // namespace sbireui
