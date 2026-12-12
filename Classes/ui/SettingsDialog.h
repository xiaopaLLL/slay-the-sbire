#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "cocos2d.h"

namespace sbireui {

class CheckBoxWidget;
class SliderWidget;

// 模态设置弹窗：弹出后背景变灰并屏蔽下层交互，弹窗本体不透明。
// 包含音量滑动条、静音/动画速度/性能统计勾选框以及纹理包切换与卡牌实时预览。
class SettingsDialog : public cocos2d::Node {
public:
    using CloseCallback = std::function<void()>;

    static SettingsDialog* create(CloseCallback onClose = nullptr);

private:
    bool initWith(CloseCallback onClose);
    void buildLeftColumn(cocos2d::Node* panel);
    void buildRightColumn(cocos2d::Node* panel);
    void buildFooter(cocos2d::Node* panel);

    void syncControlsFromSettings();
    void refreshPackPreview();
    void shiftPack(int delta);
    void nextPreviewCard();
    void playPreviewSfx();
    void resetDefaults();
    void close();

    CloseCallback onClose_;

    CheckBoxWidget* muteCheck_ = nullptr;
    SliderWidget* masterSlider_ = nullptr;
    SliderWidget* sfxSlider_ = nullptr;
    SliderWidget* bgmSlider_ = nullptr;
    cocos2d::Label* masterValueLabel_ = nullptr;
    cocos2d::Label* sfxValueLabel_ = nullptr;
    cocos2d::Label* bgmValueLabel_ = nullptr;
    CheckBoxWidget* fastAnimCheck_ = nullptr;
    CheckBoxWidget* statsCheck_ = nullptr;

    cocos2d::Label* packNameLabel_ = nullptr;
    cocos2d::Label* packDescLabel_ = nullptr;
    cocos2d::Label* previewHintLabel_ = nullptr;
    cocos2d::Node* previewAnchor_ = nullptr;

    std::vector<std::string> previewCardIds_;
    std::size_t previewCardIndex_ = 0;
    bool closing_ = false;
};

}  // namespace sbireui
