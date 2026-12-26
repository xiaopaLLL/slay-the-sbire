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

void roleCard(Node* parent, float x, float y, const RoleCardSpec& spec) {
    panel(parent, x, y, 552, 248);
    panel(parent, x, y + 123, 552, 3, spec.highlight ? kAccent : kCardBorder);
    line(parent, x - 46, y + 92, spec.header, 20, spec.highlight ? kAccent : kText, 412);
    line(parent, x + 207, y + 92, spec.status, 16, spec.ready ? kHeal : kMuted);
    panel(parent, x, y + 66, 496, 1, kCardBorder);
    if (spec.role < 0) {
        line(parent, x, y - 26, spec.emptyText, 23, kMuted);
        return;
    }
    const auto& role = sbire::characterDef(static_cast<sbire::CharacterId>(spec.role));
    portrait(parent, x - 184, y - 30, spec.role, 148);
    line(parent, x + 62, y + 30, role.name + "  ·  " + std::to_string(role.maxHp) + " 生命", 22,
         kText);
    line(parent, x + 62, y - 8, "初始遗物  " + sbire::relicName(role.startingRelic), 17, kBlock);
    paragraph(parent, x + 62, y - 63, 343, role.mechanicText, 16);
}

void rolePicker(Node* parent, float y, int selectedRole, bool disabled,
                std::function<void(int)> onSelect) {
    const auto& characters = sbire::allCharacters();
    if (characters.empty())
        return;
    const float spacing = std::min(282.0f, 1160.0f / static_cast<float>(characters.size()));
    for (std::size_t i = 0; i < characters.size(); ++i) {
        const auto role = static_cast<int>(characters[i].id);
        const float x =
            640.0f + (static_cast<float>(i) - (characters.size() - 1) * 0.5f) * spacing;
        const bool selected = selectedRole == role;
        const std::string name = roleName(role) + (selected ? " · 已选" : "");
        button(parent, x, y, spacing - 27, name,
               selected || disabled || !onSelect ? Click{}
                                                 : Click([onSelect, role] { onSelect(role); }),
               kText);
    }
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
