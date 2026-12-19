#pragma once

#include <functional>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "coop/CoopTypes.h"

namespace sbireui {
class BattleBoardView;
class CardWidget;

// 只缓存本人的视图和本地选择，网络确认以前不扣费、不操作真实牌堆。
class CoopBattleView final : public cocos2d::Node {
public:
    CREATE_FUNC(CoopBattleView);
    bool init() override;
    void refresh(const sbire::coop::View& view, bool pending, const std::string& message);
    void playConfirmed(const sbire::coop::View& v);
    void clearHover();

    std::function<void(sbire::coop::Action)> submit;
    std::function<void()> leave;

private:
    void refreshHand();
    void refreshHud();
    void refreshControls();
    void refreshLog();
    void showPreview(const std::string& id);
    void hover(cocos2d::Vec2 point);
    void selectCard(int token);
    void play(int target);

    sbire::coop::View view_;
    BattleBoardView* board_ = nullptr;
    cocos2d::Node* hud_ = nullptr;
    cocos2d::Node* log_ = nullptr;
    cocos2d::Node* cards_ = nullptr;
    cocos2d::Node* controls_ = nullptr;
    cocos2d::Node* preview_ = nullptr;
    std::vector<CardWidget*> widgets_;
    int selected_ = -1;
    int hovered_ = -1;
    bool pending_ = false;
    bool logOpen_ = true;
    int logOffset_ = 0;
    bool logDirty_ = false;
    bool controlsDirty_ = false;
    std::string message_;
};

}  // namespace sbireui
