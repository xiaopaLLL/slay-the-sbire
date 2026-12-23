#pragma once

#include "cocos2d.h"
#include "play/GameView.h"

namespace sbireui {
class BattleLogView final : public cocos2d::Node {
public:
    CREATE_FUNC(BattleLogView);
    bool init() override;
    void refresh(const sbire::play::GameView& view);

private:
    void refreshPanel();
    std::vector<std::string> entries_;
    std::string summary_;
    std::string detail_;
    int incoming_ = 0;
    int logOffset_ = 0;
    bool logOpen_ = true;
};
}  // namespace sbireui
