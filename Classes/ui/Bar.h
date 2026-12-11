#pragma once

#include "cocos2d.h"

namespace sbireui {

// 简单的血条：背景 + 按比例缩放的填充层。
class Bar : public cocos2d::Node {
public:
    static Bar* create(float width, float height, const cocos2d::Color4B& fillColor);

    void setRatio(float ratio);

private:
    bool initWith(float width, float height, const cocos2d::Color4B& fillColor);

    cocos2d::LayerColor* fill_ = nullptr;
};

}  // namespace sbireui
