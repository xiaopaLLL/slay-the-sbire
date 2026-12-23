#include "ui/GameWidgets.h"

#include <algorithm>

#include "data/CharacterLibrary.h"
#include "data/RelicLibrary.h"
#include "services/ResourcePackManager.h"

namespace sbireui::widgets {
using namespace cocos2d;

Label* line(Node* parent, float x, float y, const std::string& text, int size, const Color4B& color,
            float width) {
    auto* result = makeLabel(text, size, color);
    result->setPosition(x, y);
    if (width > 0 && result->getContentSize().width > width) {
        result->setScale(width / result->getContentSize().width);
    }
    parent->addChild(result);
    return result;
}

void paragraph(Node* parent, float x, float y, float width, const std::string& text, int size,
               const Color4B& color) {
    auto* label = makeWrappedLabel(text, size, width, color);
    label->setAlignment(TextHAlignment::CENTER);
    label->setPosition(x, y);
    parent->addChild(label);
}

void panel(Node* parent, float x, float y, float width, float height, const Color4B& color) {
    auto* background = makePanel(width, height, color);
    background->setPosition(x, y);
    parent->addChild(background);
}

void button(Node* parent, float x, float y, float width, const std::string& title, Click click,
            const Color4B& color, float height, int size) {
    auto image = [&](bool highlighted) {
        auto* node = Node::create();
        node->setContentSize(Size(width, height));
        const auto& border = click ? color : kCardBorder;
        panel(node, width / 2, height / 2, width, height, border);
        if (!highlighted) {
            panel(node, width / 2, height / 2, width - 3, height - 3, click ? kPanelLight : kPanel);
        }
        line(node, width / 2, height / 2, title, size,
             highlighted ? kBackground
             : click     ? color
                         : kMuted,
             width - 12);
        return node;
    };
    auto* normal = image(false);
    if (!click) {
        normal->setPosition(x - width / 2, y - height / 2);
        parent->addChild(normal);
        return;
    }
    auto* item = MenuItemSprite::create(normal, image(true), [click](Ref*) { click(); });
    item->setPosition(x, y);
    auto* menu = Menu::create(item, nullptr);
    menu->setPosition(Vec2::ZERO);
    parent->addChild(menu);
}

void portrait(Node* parent, float x, float y, int role, float height) {
    if (role < 0)
        return;
    auto id = static_cast<sbire::CharacterId>(role);
    const auto image = ResourcePackManager::instance().resolveCharacterImage(id);
    if (image.empty())
        return;
    if (auto* sprite = Sprite::create(image)) {
        auto s = sprite->getContentSize();
        sprite->setScale(std::min(height / s.height, 0.92f * height / s.width));
        sprite->setPosition(x, y);
        parent->addChild(sprite);
    }
}

std::string seatName(int seat, int self) {
    return std::string(seat == 0 ? "甲" : "乙") + (seat == self ? "（你）" : "");
}

std::string roleName(int role) {
    return role < 0 ? "等待选角" : sbire::characterDef(static_cast<sbire::CharacterId>(role)).name;
}

std::string relicList(const sbire::play::PlayerView& player) {
    std::string list;
    for (const auto& item : player.relics) {
        if (!list.empty())
            list += " · ";
        list += sbire::relicName(item);
    }
    return list.empty() ? "暂无遗物" : list;
}

std::string health(const sbire::play::PlayerView& player) {
    return std::to_string(player.hp) + " / " + std::to_string(player.maxHp);
}

}  // namespace sbireui::widgets
