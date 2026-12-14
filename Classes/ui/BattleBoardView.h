#pragma once

#include <functional>
#include "cocos2d.h"
#include "ui/UnitViewData.h"

namespace sbireui {
class UnitWidget;

class BattleBoardView : public cocos2d::Node {
public:
    static BattleBoardView* create(float width, float height);
    std::function<void(const std::string&)> onEnemyClick;
    void refresh(const std::vector<UnitViewData>& units);
    void setEnemyTargeting(bool enabled);
    void playPlayerAction(sbire::TargetType target, const std::string& targetId);
    void playEnemyActions();

private:
    bool initWithSize(float width, float height);
    void drawParallelogramBoard();
    void registerInputListeners();
    void refreshHighlights();
    UnitWidget* player() const;
    UnitWidget* hitTest(const cocos2d::Vec2& point) const;

    std::vector<UnitWidget*> pieces_;
    UnitWidget* hovered_ = nullptr;
    UnitWidget* pressed_ = nullptr;
    bool targetingEnabled_ = false;
};
}  // namespace sbireui
