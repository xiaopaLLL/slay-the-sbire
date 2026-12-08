#pragma once

#include <functional>
#include <string>

#include "cocos2d.h"

namespace emberui {

constexpr float kWidth = 1280.0f;
constexpr float kHeight = 720.0f;

const cocos2d::Color4B kBackground(20, 18, 26, 255);
const cocos2d::Color4B kPanel(38, 32, 48, 255);
const cocos2d::Color4B kPanelLight(52, 44, 64, 255);
const cocos2d::Color4B kText(236, 230, 220, 255);
const cocos2d::Color4B kMuted(150, 144, 158, 255);
const cocos2d::Color4B kAccent(238, 176, 88, 255);
const cocos2d::Color4B kDanger(206, 92, 84, 255);
const cocos2d::Color4B kHeal(110, 196, 128, 255);
const cocos2d::Color4B kPoison(140, 196, 96, 255);
const cocos2d::Color4B kBlock(104, 156, 214, 255);
const cocos2d::Color4B kCardBorder(92, 82, 108, 255);

inline cocos2d::Label* makeLabel(const std::string& text,
                                 int size,
                                 const cocos2d::Color4B& color = kText) {
    auto* label = cocos2d::Label::createWithSystemFont(text, "Microsoft YaHei",
                                                      static_cast<float>(size));
    label->setTextColor(color);
    return label;
}

inline cocos2d::Label* makeWrappedLabel(const std::string& text,
                                        int size,
                                        float width,
                                        const cocos2d::Color4B& color = kText) {
    auto* label = makeLabel(text, size, color);
    label->setWidth(width);
    label->setAlignment(cocos2d::TextHAlignment::LEFT);
    return label;
}

inline cocos2d::MenuItemLabel* makeButton(
    const std::string& text,
    int size,
    const std::function<void(cocos2d::Ref*)>& callback,
    const cocos2d::Color4B& color = kAccent) {
    auto* label = makeLabel(text, size, color);
    return cocos2d::MenuItemLabel::create(label, callback);
}

inline cocos2d::LayerColor* makePanel(float width,
                                      float height,
                                      const cocos2d::Color4B& color = kPanel) {
    auto* panel = cocos2d::LayerColor::create(color, width, height);
    panel->setIgnoreAnchorPointForPosition(false);
    panel->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
    return panel;
}

inline void addBackground(cocos2d::Node* parent) {
    auto* background = cocos2d::LayerColor::create(kBackground, kWidth, kHeight);
    background->setPosition(cocos2d::Vec2(0.0f, 0.0f));
    parent->addChild(background, -100);
}

inline void addTitle(cocos2d::Node* parent, const std::string& text, float y) {
    auto* title = makeLabel(text, 34, kAccent);
    title->setPosition(cocos2d::Vec2(kWidth / 2.0f, y));
    parent->addChild(title);
}

}  // namespace emberui
