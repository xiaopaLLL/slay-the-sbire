#pragma once

#include <algorithm>
#include <functional>
#include <string>

#include "cocos2d.h"
#include "services/ResourcePackManager.h"

namespace sbireui {  // 杀避尖塔 · 奶蛙抽象主题与控件工厂函数。

constexpr float kWidth = 1280.0f;
constexpr float kHeight = 720.0f;

const cocos2d::Color4B kBackground(16, 14, 24, 255);
const cocos2d::Color4B kPanel(28, 22, 42, 224);
const cocos2d::Color4B kPanelLight(46, 36, 68, 238);
const cocos2d::Color4B kText(250, 246, 236, 255);
const cocos2d::Color4B kMuted(190, 182, 206, 255);
const cocos2d::Color4B kAccent(255, 222, 68, 255);   // 奶蛙柠檬黄
const cocos2d::Color4B kDanger(255, 92, 92, 255);    // 不知火绯红
const cocos2d::Color4B kHeal(112, 234, 128, 255);    // 奶蛙荧光绿
const cocos2d::Color4B kPoison(174, 246, 88, 255);   // 过期豆奶毒绿
const cocos2d::Color4B kBlock(96, 198, 255, 255);    // 护肚天蓝
const cocos2d::Color4B kCardBorder(132, 112, 168, 255);

constexpr const char* kGameFont = "fonts/ZCOOLKuaiLe-Regular.ttf";

inline cocos2d::Label* makeLabel(const std::string& text, int size,
                                 const cocos2d::Color4B& color = kText) {
    cocos2d::Label* label = nullptr;
    if (cocos2d::FileUtils::getInstance()->isFileExist(kGameFont)) {
        label = cocos2d::Label::createWithTTF(text, kGameFont, static_cast<float>(size));
    }
    if (label == nullptr) {
        label = cocos2d::Label::createWithSystemFont(text, "Microsoft YaHei",
                                                     static_cast<float>(size));
    }
    label->setTextColor(color);
    label->enableShadow(cocos2d::Color4B(0, 0, 0, 175), cocos2d::Size(1.5f, -1.5f), 2);
    return label;
}

inline cocos2d::Label* makeWrappedLabel(const std::string& text, int size, float width,
                                        const cocos2d::Color4B& color = kText) {
    auto* label = makeLabel(text, size, color);
    label->setWidth(width);
    label->setAlignment(cocos2d::TextHAlignment::LEFT);
    return label;
}

inline cocos2d::MenuItemLabel* makeButton(const std::string& text, int size,
                                          const std::function<void(cocos2d::Ref*)>& callback,
                                          const cocos2d::Color4B& color = kAccent) {
    auto* label = makeLabel(text, size, color);
    return cocos2d::MenuItemLabel::create(label, callback);
}

inline cocos2d::LayerColor* makePanel(float width, float height,
                                      const cocos2d::Color4B& color = kPanel) {
    auto* panel = cocos2d::LayerColor::create(color, width, height);
    panel->setIgnoreAnchorPointForPosition(false);
    panel->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
    return panel;
}

inline void addBackground(cocos2d::Node* parent, const std::string& bgKey = "menu",
                          GLubyte scrimAlpha = 44) {
    auto* base = cocos2d::LayerColor::create(kBackground, kWidth, kHeight);
    base->setPosition(cocos2d::Vec2::ZERO);
    parent->addChild(base, -100);

    const std::string resolved =
        ResourcePackManager::instance().resolveImage("images/backgrounds/" + bgKey + ".jpg");
    if (!resolved.empty()) {
        if (auto* sprite = cocos2d::Sprite::create(resolved)) {
            const auto s = sprite->getContentSize();
            if (s.width > 0.0f && s.height > 0.0f) {
                const float scale = std::max(kWidth / s.width, kHeight / s.height);
                sprite->setScale(scale);
            }
            sprite->setPosition(cocos2d::Vec2(kWidth * 0.5f, kHeight * 0.5f));
            parent->addChild(sprite, -99);
        }
    }

    if (scrimAlpha > 0) {
        auto* scrim =
            cocos2d::LayerColor::create(cocos2d::Color4B(10, 8, 18, scrimAlpha), kWidth, kHeight);
        scrim->setPosition(cocos2d::Vec2::ZERO);
        parent->addChild(scrim, -98);
    }
}

inline void addTitle(cocos2d::Node* parent, const std::string& text, float y) {
    auto* title = makeLabel(text, 36, kAccent);
    title->setPosition(cocos2d::Vec2(kWidth / 2.0f, y));
    parent->addChild(title);
}

}  // namespace sbireui
