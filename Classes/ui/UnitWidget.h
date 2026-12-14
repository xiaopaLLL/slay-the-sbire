#pragma once

#include "cocos2d.h"
#include "ui/UnitViewData.h"

namespace sbireui {
class UnitInfoBar;

// 一个角色的显示和动画。站位、鼠标事件和选敌规则由棋盘处理。
class UnitWidget : public cocos2d::Node {
public:
    static UnitWidget* create(const UnitViewData& data);
    void refresh(const UnitViewData& data);

    const std::string& id() const { return data_.id; }
    bool isAlly() const { return data_.isAlly; }
    bool isAlive() const { return data_.alive; }

    enum class Highlight { None, Hovered, Targetable, Pressed };
    void setHighlight(Highlight state);
    bool containsPoint(const cocos2d::Vec2& boardPoint) const;

    void playAttack(const cocos2d::Vec2& targetPosition);
    void playSpin();
    void playIntent(const cocos2d::Vec2& targetPosition);

private:
    bool initWith(const UnitViewData& data);
    void createBase();
    void createCharacter();
    void createInfoBar();

    void playStateChanges(const UnitViewData& before, const UnitViewData& after);
    void playHit();
    void playBlock();
    void playPoison();
    void playBuff();
    void playDeath();
    void flash(const cocos2d::Color3B& color);

    UnitViewData data_;
    cocos2d::Node* body_ = nullptr;  // 底座和立绘一起前冲，信息栏留在原位。
    cocos2d::Node* character_ = nullptr;
    cocos2d::DrawNode* ring_ = nullptr;
    UnitInfoBar* infoBar_ = nullptr;
};
}  // namespace sbireui
