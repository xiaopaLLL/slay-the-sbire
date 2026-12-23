#pragma once

#include <functional>
#include <string>

#include "cocos2d.h"

namespace sbire::play {
struct EnemyView;
}

namespace sbireui {

class Bar;

// 单个敌人的面板：名字、血条、护盾/中毒/力量、意图。
// 只有处于“选择目标”状态时才接收点击。
class EnemyWidget : public cocos2d::Node {
public:
    using Callback = std::function<void(const std::string&)>;

    static EnemyWidget* create(const sbire::play::EnemyView& enemy, float width, float height,
                               Callback onClick);

    void refresh(const sbire::play::EnemyView& enemy);
    void setTargetable(bool targetable);
    void setSelected(bool selected);

private:
    bool initWith(const sbire::play::EnemyView& enemy, float width, float height, Callback onClick);

    cocos2d::LayerColor* border_ = nullptr;
    cocos2d::Label* nameLabel_ = nullptr;
    cocos2d::Label* hpLabel_ = nullptr;
    cocos2d::Label* statusLabel_ = nullptr;
    cocos2d::Label* intentLabel_ = nullptr;
    cocos2d::Label* targetHint_ = nullptr;
    Bar* hpBar_ = nullptr;
    std::string id_;
    bool targetable_ = false;
    bool selected_ = false;
    Callback onClick_;
};

}  // namespace sbireui
