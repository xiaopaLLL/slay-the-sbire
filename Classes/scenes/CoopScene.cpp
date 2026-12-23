#include "scenes/CoopScene.h"

#include <algorithm>
#include <string>

#include "data/CharacterLibrary.h"
#include "data/RelicLibrary.h"
#include "scenes/MainMenuScene.h"
#include "ui/CoopBattleView.h"
#include "ui/CoopWidgets.h"
#include "ui/Theme.h"
#include "ui/UIEditBox/UIEditBox.h"

USING_NS_CC;
using namespace sbireui;
using namespace sbireui::coopui;
using sbire::net::Link;

namespace {

std::string trim(std::string text) {
    const auto start = text.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) {
        return {};
    }
    return text.substr(start, text.find_last_not_of(" \t\r\n") - start + 1);
}

int parsePort(const std::string& text) {
    if (text.empty() || text.size() > 5 ||
        text.find_first_not_of("0123456789") != std::string::npos) {
        return 0;
    }
    int value = 0;
    for (char c : text) {
        value = value * 10 + c - '0';
    }
    return value;
}

ui::EditBox* input(Node* parent, float x, float y, float w, const std::string& value,
                   const char* hint, int maxLength, bool numeric = false) {
    panel(parent, x, y, w, 46, kCardBorder);
    panel(parent, x, y, w - 3, 43, kBackground);
    // 背景由上面的面板绘制。3.17.0 用空路径加载背景会解引用空指针。
    auto* background = ui::Scale9Sprite::create();
    background->setVisible(false);
    auto* box = ui::EditBox::create(Size(w - 20, 40), background);
    box->setPosition(Vec2(x, y));
    box->setInputMode(numeric ? ui::EditBox::InputMode::NUMERIC
                              : ui::EditBox::InputMode::SINGLE_LINE);
    box->setInputFlag(ui::EditBox::InputFlag::SENSITIVE);
    box->setReturnType(ui::EditBox::KeyboardReturnType::DONE);
    box->setFont("Microsoft YaHei", 19);
    box->setFontColor(kText);
    box->setPlaceholderFont("Microsoft YaHei", 17);
    box->setPlaceholderFontColor(kMuted);
    box->setPlaceHolder(hint);
    box->setMaxLength(maxLength);
    box->setText(value.c_str());
    parent->addChild(box);
    return box;
}

}  // namespace

bool CoopScene::init() {
    if (!Scene::init()) {
        return false;
    }
    addBackground(this);
    content_ = Node::create();
    addChild(content_);
    showEntry();
    scheduleUpdate();
    return true;
}

void CoopScene::onExit() {
    unscheduleUpdate();
    peer_.leave();
    Scene::onExit();
}

void CoopScene::update(float) {
    peer_.update();
    if (leaving_) {
        return;
    }
    if (peer_.revision() != seenRevision_ || dirty_) {
        seenRevision_ = peer_.revision();
        dirty_ = false;
        if (peer_.inBattle() && battle_ != nullptr) {
            battle_->setPending(peer_.pending());
            battle_->setMessage(peer_.message());
            battle_->refresh();
        } else {
            rebuild();
        }
    }
}

void CoopScene::rebuild() {
    content_->removeAllChildren();
    battle_ = nullptr;

    if (peer_.link() == Link::Closed) {
        message_ = peer_.message();
        if (entry_ == Entry::Choose) {
            showEntry();
        } else {
            showConnect();
        }
        return;
    }
    if (peer_.inBattle()) {
        showBattle();
        return;
    }
    if (!peer_.hasSession()) {
        showEntry();
        return;
    }
    if (peer_.hosting()) {
        showLobby();
        return;
    }
    if (peer_.link() == Link::Joining) {
        showJoining();
        return;
    }
    showLobby();
}

void CoopScene::showEntry() {
    entry_ = Entry::Choose;
    addTitle(content_, "双人合作", 590);
    line(content_, 640, 540, "和同一局域网内的队友一起挑战一场战斗", 18, kMuted);
    button(content_, 640, 430, 620, "创建房间", [this] {
        entry_ = Entry::Host;
        showConnect();
    }, kAccent, 70, 24);
    button(content_, 640, 330, 620, "加入房间", [this] {
        entry_ = Entry::Join;
        showConnect();
    }, kBlock, 70, 24);
    button(content_, 640, 230, 300, "返回主菜单", [this] { returnToMenu(); }, kMuted, 48, 18);
    const std::string status = !message_.empty() ? message_ : peer_.message();
    if (!status.empty()) {
        line(content_, 640, 150, status, 17, kDanger, 1000);
    }
}

void CoopScene::showConnect() {
    const bool host = entry_ == Entry::Host;
    auto& form = host ? hostForm_ : joinForm_;

    button(content_, 100, 673, 150, "返回选择", [this] {
        entry_ = Entry::Choose;
        showEntry();
    }, kMuted, 38, 17);
    addTitle(content_, host ? "创建房间" : "加入房间", 592);
    line(content_, 640, 542,
         host ? "建房后，把大厅显示的本机地址和端口告诉队友。"
              : "填写房主分享的 IPv4 地址和端口。",
         18, kMuted);
    panel(content_, 640, 360, 620, 390);

    const float nameY = host ? 418.0f : 490.0f;
    const float portY = 346.0f;
    line(content_, 456, nameY, "你的昵称", 19);
    auto* name = input(content_, 714, nameY, 360, form.nickname, "1 到 12 个字", 12);
    ui::EditBox* address = nullptr;
    if (!host) {
        line(content_, 456, 418, "房主地址", 19);
        address = input(content_, 714, 418, 360, form.address, "房主的 IPv4 地址", 15);
    }
    line(content_, 456, portY, host ? "房间端口" : "房主端口", 19);
    auto* port = input(content_, 714, portY, 360, form.port, "1 到 65535", 5, true);

    auto* feedback = line(content_, 640, 270, message_, 17, kDanger, 580);
    if (message_.empty()) {
        feedback->setString(host ? "默认端口 32172，若被占用可更换。"
                                 : "同一台电脑双开时，房主地址可填 127.0.0.1。");
        feedback->setTextColor(kMuted);
    }

    auto save = [&form, name, port, address] {
        form.nickname = trim(name->getText());
        form.port = trim(port->getText());
        if (address) {
            form.address = trim(address->getText());
        }
    };
    auto confirm = [this, host, &form, save, feedback] {
        save();
        if (form.nickname.empty() || form.nickname.size() > 12) {
            feedback->setTextColor(kDanger);
            feedback->setString("昵称长度应为 1 到 12 个字");
            return;
        }
        const int number = parsePort(form.port);
        if (number <= 0 || number > 65535) {
            feedback->setTextColor(kDanger);
            feedback->setString("端口应在 1 到 65535 之间");
            return;
        }
        const bool ok = host ? peer_.host(form.nickname, number)
                             : peer_.join(form.nickname, form.address, number);
        if (!ok) {
            feedback->setTextColor(kDanger);
            feedback->setString(peer_.message());
            return;
        }
        message_.clear();
        seenRevision_ = -1;
        dirty_ = true;
    };
    button(content_, 640, 190, 360, host ? "确认创建" : "确认加入", confirm,
           host ? kAccent : kBlock, 48, 20);
}

void CoopScene::showJoining() {
    addTitle(content_, "正在加入房间", 442);
    line(content_, 640, 370, joinForm_.address + "  ·  " + joinForm_.port, 24);
    line(content_, 640, 320, peer_.message(), 17, kDanger, 900);
    button(content_, 640, 250, 220, "取消连接", [this] {
        peer_.leave();
        entry_ = Entry::Join;
        message_ = "已取消连接";
        dirty_ = true;
    }, kMuted);
}

void CoopScene::showLobby() {
    const auto& session = peer_.session();
    const auto& lobby = session.lobby();
    const int self = peer_.seat();

    button(content_, 100, 673, 150, "离开房间", [this] {
        peer_.leave();
        returnToMenu();
    }, kMuted, 38, 17);
    addTitle(content_, "等待集结", 660);
    const std::string address = peer_.hosting() ? peer_.localAddresses() : joinForm_.address;
    line(content_, 640, 604,
         "房主地址  " + (address.empty() ? std::string("正在获取") : address) +
             "     端口  " + std::to_string(peer_.port()),
         20, kBlock, 1140);
    line(content_, 640, 569, "双方可选择同一角色。换角色会取消本人的准备。", 17, kMuted);

    for (int i = 0; i < sbire::coop::kSeats; ++i) {
        const auto& player = lobby.players[i];
        const float x = i == 0 ? 351.0f : 929.0f;
        const bool isSelf = i == self;
        panel(content_, x, 408, 552, 248);
        panel(content_, x, 531, 552, 3, isSelf ? kAccent : kCardBorder);
        const std::string who = seatName(i, self) + (i == 0 ? " · 房主" : " · 成员");
        line(content_, x - 46, 500, who + "    " + (player.name.empty() ? "空位" : player.name),
             20, isSelf ? kAccent : kText, 412);
        line(content_, x + 207, 500,
             player.ready ? "已准备" : (player.role < 0 ? "选角中" : "未准备"),
             16, player.ready ? kHeal : kMuted);
        panel(content_, x, 474, 496, 1, kCardBorder);
        if (player.role < 0) {
            line(content_, x, 382, player.name.empty() ? "等待队友加入" : "选择下方角色",
                 23, kMuted);
            continue;
        }
        const auto& role = sbire::characterDef(static_cast<sbire::CharacterId>(player.role));
        portrait(content_, x - 184, 378, player.role, 148);
        line(content_, x + 62, 438, role.name + "  ·  " + std::to_string(role.maxHp) + " 生命",
             22, kText);
        line(content_, x + 62, 400, "初始遗物  " + sbire::relicName(role.startingRelic), 17,
             kBlock);
        paragraph(content_, x + 62, 345, 343, role.mechanicText, 16);
    }

    for (int role = 0; role < 2; ++role) {
        const bool selected = lobby.players[self].role == role;
        const std::string name = roleName(role) + (selected ? " · 已选" : "");
        button(content_, role == 0 ? 499.0f : 781.0f, 235, 255, name,
               [this, role] { peer_.setRole(role); },
               role == 0 ? kAccent : kBlock, 48, 19);
    }

    const bool ready = lobby.players[self].ready;
    button(content_, 500, 160, 260, ready ? "取消准备" : "准备", [this, ready] {
        if (!peer_.setReady(!ready)) {
            message_ = "请先选择角色";
            dirty_ = true;
        }
    }, kHeal, 48, 19);

    if (peer_.hosting()) {
        if (peer_.canStart()) {
            button(content_, 780, 160, 260, "开始冒险", [this] { peer_.start(); }, kAccent, 48, 19);
        } else {
            line(content_, 780, 160, "等待双方准备", 18, kMuted);
        }
    } else {
        line(content_, 780, 160, "等待房主开始", 18, kMuted);
    }

    const std::string status = !message_.empty() ? message_ : peer_.message();
    if (!status.empty()) {
        line(content_, 640, 80, status, 17, kDanger, 1100);
    } else {
        line(content_, 640, 80, "需要持续在线，途中退出将结束本局。", 16, kMuted, 1100);
    }
}

void CoopScene::showBattle() {
    if (battle_ != nullptr || !peer_.inBattle()) {
        return;
    }
    auto& session = peer_.session();
    const int self = peer_.seat();
    const int role = session.lobby().players[self].role;
    battle_ = CoopBattleView::create(session.battle(), self, role, "联机试炼");
    if (battle_ == nullptr) {
        message_ = "战斗界面创建失败";
        return;
    }
    battle_->onAction = [this](const sbire::coop::Action& action) {
        if (!peer_.submitAction(action)) {
            message_ = peer_.message();
            if (battle_ != nullptr) {
                battle_->setMessage(message_);
            }
        }
    };
    battle_->onLeave = [this] { returnToMenu(); };
    battle_->canSubmit = [this] { return peer_.link() == Link::Active; };
    battle_->setPending(peer_.pending());
    battle_->setMessage(peer_.message());
    content_->addChild(battle_);
}

void CoopScene::returnToMenu() {
    if (leaving_) {
        return;
    }
    leaving_ = true;
    peer_.leave();
    Director::getInstance()->replaceScene(MainMenuScene::createScene());
}
