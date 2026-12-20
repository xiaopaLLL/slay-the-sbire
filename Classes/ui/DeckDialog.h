#pragma once

#include <functional>
#include <string>
#include <vector>

#include "cocos2d.h"

namespace sbireui {

// 牌组查看弹窗：半透明遮罩 + 居中面板 + 滚轮浏览。
// 只复用现有 CardWidget，不改变牌组数据。
class DeckDialog : public cocos2d::Node {
public:
    using CloseCallback = std::function<void()>;

    static DeckDialog* create(const std::vector<std::string>& cardIds,
                              CloseCallback onClose = nullptr);

    void onExit() override;

private:
    bool initWith(const std::vector<std::string>& cardIds, CloseCallback onClose);
    void buildCards(const std::vector<std::string>& cardIds);
    void updateScroll();
    void close();

    cocos2d::Node* content_ = nullptr;
    cocos2d::LayerColor* scrollThumb_ = nullptr;
    cocos2d::EventListenerMouse* mouseListener_ = nullptr;
    cocos2d::EventListenerKeyboard* keyListener_ = nullptr;
    cocos2d::EventListenerTouchOneByOne* touchListener_ = nullptr;

    CloseCallback onClose_;
    float scrollOffset_ = 0.0f;
    float maxScroll_ = 0.0f;
    bool closing_ = false;
};

}  // namespace sbireui
