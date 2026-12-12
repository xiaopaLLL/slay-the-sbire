#pragma once

#include <functional>
#include <string>

#include "cocos2d.h"

namespace sbireui {

// 自绘勾选框控件（支持点击方框或右侧文字切换状态），用于设置面板的开关选项。
class CheckBoxWidget : public cocos2d::Node {
public:
    using Callback = std::function<void(bool)>;

    static CheckBoxWidget* create(const std::string& label, bool checked, Callback onToggled);

    bool checked() const {
        return checked_;
    }
    void setChecked(bool checked, bool notify = false);

private:
    bool initWith(const std::string& label, bool checked, Callback onToggled);
    void refreshVisual();

    bool checked_ = false;
    Callback onToggled_;

    cocos2d::LayerColor* boxBorder_ = nullptr;
    cocos2d::LayerColor* boxFill_ = nullptr;
    cocos2d::DrawNode* checkMark_ = nullptr;
    cocos2d::Label* label_ = nullptr;
};

}  // namespace sbireui
