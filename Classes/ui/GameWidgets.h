#pragma once

#include <functional>
#include <string>

#include "play/GameView.h"
#include "ui/Theme.h"

namespace sbireui::widgets {

using Click = std::function<void()>;

cocos2d::Label* line(cocos2d::Node* parent, float x, float y, const std::string& text, int size,
                     const cocos2d::Color4B& color = kText, float width = 0);
void paragraph(cocos2d::Node* parent, float x, float y, float width, const std::string& text,
               int size, const cocos2d::Color4B& color = kMuted);
void panel(cocos2d::Node* parent, float x, float y, float width, float height,
           const cocos2d::Color4B& color = kPanel);
void button(cocos2d::Node* parent, float x, float y, float width, const std::string& title,
            Click click, const cocos2d::Color4B& color = kAccent, float height = 44, int size = 19);
struct RoleCardSpec {
    std::string header;
    std::string status;
    std::string emptyText = "选择下方角色";
    int role = -1;
    bool highlight = false;
    bool ready = false;
};

void roleCard(cocos2d::Node* parent, float x, float y, const RoleCardSpec& spec);
void rolePicker(cocos2d::Node* parent, float y, int selectedRole, bool disabled,
                std::function<void(int)> onSelect);

void portrait(cocos2d::Node* parent, float x, float y, int role, float height);
std::string seatName(int seat, int self);
std::string roleName(int role);
std::string relicList(const sbire::play::PlayerView& player);
std::string health(const sbire::play::PlayerView& player);

}  // namespace sbireui::widgets
