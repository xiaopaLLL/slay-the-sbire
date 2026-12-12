#pragma once

#include <functional>

#include "cocos2d.h"

namespace sbireui {

// 自绘滑动条控件（支持点击定位与拖拽），用于设置面板的音量调节。
class SliderWidget : public cocos2d::Node {
public:
    using Callback = std::function<void(float)>;

    static SliderWidget* create(float width, float initialValue, Callback onChanged,
                                Callback onReleased = nullptr);

    float value() const {
        return value_;
    }
    void setValue(float value, bool notify = false);
    void setEnabled(bool enabled);

private:
    bool initWith(float width, float initialValue, Callback onChanged, Callback onReleased);
    void updateFromTouch(cocos2d::Touch* touch);
    void refreshVisual();

    float trackWidth_ = 200.0f;
    float value_ = 0.0f;
    bool enabled_ = true;
    bool dragging_ = false;
    Callback onChanged_;
    Callback onReleased_;

    cocos2d::LayerColor* trackBg_ = nullptr;
    cocos2d::LayerColor* fillBar_ = nullptr;
    cocos2d::LayerColor* knobBorder_ = nullptr;
    cocos2d::LayerColor* knobCore_ = nullptr;
};

}  // namespace sbireui
