#include "scenes/CoopScene.h"

#include <random>

#include "core/Relic.h"
#include "data/CharacterLibrary.h"
#include "data/RelicLibrary.h"
#include "scenes/MainMenuScene.h"
#include "ui/CoopBattleView.h"
#include "ui/CoopWidgets.h"
#include "ui/UIEditBox/UIEditBox.h"

USING_NS_CC;
using namespace sbireui;
using namespace sbireui::coopui;
using sbire::coop::Op;
using sbire::coop::Stage;
using sbire::net::Link;
using std::to_string;

namespace {
// 整行都可点击。选择身份只切换表单，确认之后才开始监听或连接。
void roomOption(Node* parent, float y, const std::string& title, const std::string& hint,
                const Color4B& color, Click click) {
    auto image = [&](bool pressed) {
        auto* row = Node::create();
        row->setContentSize(Size(620, 104));
        panel(row, 310, 52, 620, 104, pressed ? kPanelLight : kPanel);
        panel(row, 2, 52, 4, 104, color);
        line(row, 38, 70, title, 24, color)->setAnchorPoint(Vec2(0, 0.5f));
        line(row, 38, 32, hint, 17, kText, 500)->setAnchorPoint(Vec2(0, 0.5f));
        auto* arrow = DrawNode::create();
        arrow->drawSegment(Vec2(570, 62), Vec2(580, 52), 1.5f, Color4F(color));
        arrow->drawSegment(Vec2(580, 52), Vec2(570, 42), 1.5f, Color4F(color));
        row->addChild(arrow);
        return row;
    };
    auto* item = MenuItemSprite::create(image(false), image(true), [click](Ref*) { click(); });
    auto* menu = Menu::create(item, nullptr);
    menu->setPosition(640, y);
    parent->addChild(menu);
}

ui::EditBox* input(Node* parent, float x, float y, float w, const std::string& value,
                   const char* hint, int maxLength, bool numeric = false) {
    panel(parent, x, y, w, 46, kCardBorder);
    panel(parent, x, y, w - 3, 43, kBackground);
    auto* box = ui::EditBox::create(Size(w - 20, 40), "", ui::Widget::TextureResType::LOCAL);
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

std::string trimmed(std::string text) {
    const auto start = text.find_first_not_of(" \t\r\n");
    if (start == std::string::npos)
        return {};
    return text.substr(start, text.find_last_not_of(" \t\r\n") - start + 1);
}

std::string startCaption(const sbire::coop::View& v) {
    if (v.other().name.empty())
        return "等待乙加入";
    for (int i = 0; i < sbire::coop::kSeats; ++i) {
        const auto& p = v.players[i];
        const std::string seat = i == 0 ? "甲" : "乙";
        if (p.role < 0)
            return "等待" + seat + "选角";
        if (!p.ready)
            return "等待" + seat + "准备";
    }
    return v.self == 0 ? "开始冒险" : "等待房主开始";
}
}  // namespace

bool CoopScene::init() {
    if (!Scene::init())
        return false;
    addBackground(this);
    content_ = Node::create();
    addChild(content_);
    peer_.onBattleEvent = [this](const View& v) {
        if (battle_)
            battle_->playConfirmed(v);
    };
    update(0);
    scheduleUpdate();
    return true;
}

void CoopScene::onExit() {
    unscheduleUpdate();
    peer_.leave();
    Scene::onExit();
}

void CoopScene::update(float) {
    if (leaving_)
        return;
    peer_.update();
    const auto& v = peer_.view();
    const Link current = peer_.link();
    const bool changed = link_ != current || revision_ != v.revision ||
                         pending_ != peer_.pending() || message_ != peer_.message();
    const bool fighting =
        current == Link::Active && (v.stage == Stage::Battle || v.stage == Stage::Loading);
    if (current == Link::Active && v.stage != Stage::Lobby)
        inRun_ = true;
    if (confirmation_ && current != Link::Active) {
        confirmation_->removeFromParent();
        confirmation_ = nullptr;
    }

    // 所有换页放在帧更新中执行，避免在输入回调中移除当前控件。
    link_ = current;
    revision_ = v.revision;
    if (v.step != step_)
        reportPage_ = -1;
    step_ = v.step;
    turn_ = v.turn;
    pending_ = peer_.pending();
    message_ = peer_.message();
    if (fighting && battle_) {
        // 悬停单独同步，不会提升游戏版本号。
        battle_->refresh(v, pending_, message_);
        if (v.stage == Stage::Loading && !v.me().ready && !pending_) {
            // 首帧已经构建完棋盘和本人手牌。两边分别确认，才能开放这一场。
            peer_.submit({Op::Loaded});
        }
    } else if (changed) {
        rebuild();
    }
}

void CoopScene::send(sbire::coop::Action action) {
    if (leaving_ || confirmation_ || peer_.link() != Link::Active)
        return;
    const auto& v = peer_.view();
    // 画面切换之前的第二次点击不能成为新阶段的一次操作。
    if (v.step != step_ || v.turn != turn_)
        return;
    peer_.submit(action);
}

void CoopScene::rebuild() {
    content_->removeAllChildren();
    battle_ = nullptr;
    const auto& v = peer_.view();
    if (link_ == Link::Closed && inRun_) {
        addTitle(content_, "本局中断", 460);
        line(content_, 640, 385, message_, 21, kText, 1060);
        line(content_, 640, 335, "本局不计胜负。请回到主菜单，重新创建房间。", 18, kMuted);
        button(content_, 640, 240, 232, "返回主菜单", [this] { returnToMenu(); });
    } else if (link_ == Link::Joining) {
        addTitle(content_, "正在加入房间", 442);
        line(content_, 640, 370, address_ + "  ·  " + joinForm_.port, 24);
        button(content_, 640, 264, 200, "取消连接", [this] { peer_.leave(); }, kMuted);
    } else if (link_ == Link::Idle || link_ == Link::Closed) {
        if (entry_ == Entry::Choose)
            showEntry();
        else
            showConnect();
    } else if (v.stage == Stage::Lobby) {
        showLobby(v);
    } else if (v.stage == Stage::Loading || v.stage == Stage::Battle) {
        battle_ = CoopBattleView::create();
        battle_->submit = [this](sbire::coop::Action a) { send(a); };
        battle_->leave = [this] { requestLeave(); };
        content_->addChild(battle_);
        battle_->refresh(v, pending_, message_);
    } else if (reportPage_ >= 0 && (v.stage == Stage::Reward || sbire::coop::terminal(v.stage))) {
        showReport(v);
    } else if (sbire::coop::terminal(v.stage)) {
        showResult(v);
    } else {
        showHeader(v);
        if (v.stage == Stage::Map)
            showMap(v);
        else
            showChoices(v);
    }
}

void CoopScene::selectEntry(Entry entry) {
    if (leaving_ || (peer_.link() != Link::Idle && peer_.link() != Link::Closed))
        return;
    if (entry == Entry::Choose)
        peer_.leave();  // 清除上一次连接失败的提示，保留两份表单。
    entry_ = entry;
    revision_ = -1;  // 下一帧再移除当前菜单，避免在点击回调中销毁控件。
}

void CoopScene::showEntry() {
    button(content_, 102, 673, 150, "返回主菜单", [this] { returnToMenu(); }, kMuted, 38, 17);
    addTitle(content_, "双人合作", 583);
    line(content_, 640, 534, "和同一局域网内的队友一起探索灰烬回廊", 18, kMuted);
    roomOption(content_, 438, "创建房间", "担任房主，将房间地址和端口分享给队友。", kAccent,
               [this] { selectEntry(Entry::Host); });
    roomOption(content_, 302, "加入房间", "使用房主发来的地址和端口加入队伍。", kBlock,
               [this] { selectEntry(Entry::Join); });
    line(content_, 640, 152, "两人需使用同一版本。开局后一方退出或断线，本局将结束。", 17, kMuted);
}

void CoopScene::showConnect() {
    const bool host = entry_ == Entry::Host;
    auto* form = host ? &hostForm_ : &joinForm_;
    const auto& color = host ? kAccent : kBlock;
    const float portY = host ? 346.0f : 290.0f;
    const float nameY = portY + (host ? 72.0f : 144.0f);
    line(content_, 640, 592, host ? "创建房间" : "加入房间", 34, color);
    line(content_, 640, 542,
         host ? "建房后，大厅会显示可分享的地址和端口。" : "请填写房主分享的 IPv4 地址和端口。", 18,
         kMuted);
    const float top = nameY + 56;
    const float bottom = portY - 176;
    panel(content_, 640, (top + bottom) / 2, 620, top - bottom);
    panel(content_, 640, top - 1, 620, 2, color);
    line(content_, 456, nameY, "你的昵称", 19);
    auto* name = input(content_, 714, nameY, 360, form->nickname, "1 到 12 个字", 12);
    ui::EditBox* address = nullptr;
    if (!host) {
        line(content_, 456, portY + 72, "房主地址", 19);
        address = input(content_, 714, portY + 72, 360, address_, "房主的 IPv4 地址", 15);
    }
    line(content_, 456, portY, host ? "房间端口" : "房主端口", 19);
    auto* port = input(content_, 714, portY, 360, form->port, "1 到 65535", 5, true);
    auto* feedback = line(content_, 640, portY - 58, message_, 17, kDanger, 590);
    if (message_.empty()) {
        feedback->setString(host ? "默认端口为 32172，若已被占用可更换。"
                                 : "同一台电脑双开时，房主地址可填 127.0.0.1。");
        feedback->setTextColor(kMuted);
    }
    auto save = [this, form, name, port, address] {
        form->nickname = trimmed(name->getText());
        form->port = trimmed(port->getText());
        if (address)
            address_ = trimmed(address->getText());
    };
    button(
        content_, 102, 673, 150, "返回选择",
        [this, save] {
            save();
            selectEntry(Entry::Choose);
        },
        kMuted, 38, 17);
    auto connect = [this, host, form, save, feedback] {
        if (leaving_ || entry_ == Entry::Choose ||
            (peer_.link() != Link::Idle && peer_.link() != Link::Closed))
            return;
        save();
        feedback->setTextColor(kDanger);
        int number = 0;
        const auto& digits = form->port;
        if (digits.size() <= 5 && digits.find_first_not_of("0123456789") == std::string::npos) {
            for (char c : digits) number = number * 10 + c - '0';
        }
        if (number <= 0 || number > 65535) {
            feedback->setString("端口应在 1 到 65535 之间");
            return;
        }
        if (host)
            peer_.host(form->nickname, number, std::random_device{}());
        else
            peer_.join(form->nickname, address_, number);
        feedback->setString(peer_.message());
    };
    button(content_, 640, portY - 116, 360, host ? "确认创建" : "确认加入", connect, color, 48, 20);
}

void CoopScene::showLobby(const View& v) {
    auto* root = content_;
    button(root, 100, 673, 150, "离开房间", [this] { requestLeave(); }, kMuted, 38, 17);
    addTitle(root, "等待集结", 660);
    const auto address = v.self == 0 ? peer_.localAddresses() : address_;
    line(root, 640, 604, "房主地址  " + address + "     端口  " + to_string(peer_.port()), 20,
         kBlock, 1140);
    line(root, 640, 569, "双方可选择同一角色。换角色会取消本人的准备。", 17, kMuted);

    for (int i = 0; i < sbire::coop::kSeats; ++i) {
        const auto& p = v.players[i];
        float x = i == 0 ? 351.0f : 929.0f;
        const bool self = i == v.self;
        panel(root, x, 408, 552, 248);
        panel(root, x, 531, 552, 3, self ? kAccent : kCardBorder);
        const std::string who = seatName(i, v.self) + (i == 0 ? " · 房主" : " · 成员");
        line(root, x - 46, 500, who + "    " + p.name, 20, self ? kAccent : kText, 412);
        line(root, x + 207, 500,
             p.name.empty() ? "空位"
             : p.ready      ? "已准备"
                            : "未准备",
             16, p.ready ? kHeal : kMuted);
        panel(root, x, 474, 496, 1, kCardBorder);
        if (p.role < 0) {
            line(root, x, 382, p.name.empty() ? "等待队友加入" : "选择下方角色", 23, kMuted);
            continue;
        }
        const auto& role = sbire::characterDef(static_cast<sbire::CharacterId>(p.role));
        portrait(root, x - 184, 378, p.role, 148);
        line(root, x + 62, 438, role.name + "  ·  " + to_string(role.maxHp) + " 生命", 22, kText);
        line(root, x + 62, 400, "初始遗物  " + sbire::relicName(role.startingRelic), 17, kBlock);
        paragraph(root, x + 62, 345, 343, role.mechanicText, 16);
    }
    for (int role = 0; role < 2; ++role) {
        const bool selected = v.me().role == role;
        std::string name = roleName(role) + (selected ? " · 已选" : "");
        button(root, role == 0 ? 499.0f : 781.0f, 235, 255, name,
               selected || pending_ ? Click{} : Click([this, role] { send({Op::Select, role}); }),
               kText);
    }
    const bool ready = v.me().ready;
    button(root, 499, 166, 255, ready ? "取消准备" : "准备",
           v.me().role < 0 || pending_ ? Click{}
                                       : Click([this, ready] { send({Op::Ready, ready ? 0 : 1}); }),
           ready ? kText : kHeal);
    const bool canStart = v.self == 0 && v.me().ready && v.other().ready;
    button(root, 781, 166, 255, startCaption(v),
           canStart ? Click([this] { send({Op::Start}); }) : Click{});
    line(root, 640, 103, pending_ ? "等待房主确认" : message_, 17, kDanger, 1120);
    line(root, 640, 53, "需要持续在线，途中退出将结束双方的冒险。本局不能断线续玩。", 17, kMuted);
}

void CoopScene::requestLeave() {
    if (leaving_ || confirmation_)
        return;
    if (!inRun_ || link_ != Link::Active) {
        returnToMenu();
        return;
    }
    if (battle_)
        battle_->clearHover();
    confirmation_ = Node::create();
    addChild(confirmation_, 100);
    panel(confirmation_, 640, 360, 1280, 720, Color4B(8, 6, 14, 207));
    auto* swallow = EventListenerTouchOneByOne::create();
    swallow->setSwallowTouches(true);
    swallow->onTouchBegan = [](Touch*, Event*) { return true; };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(swallow, confirmation_);
    panel(confirmation_, 640, 360, 650, 238);
    line(confirmation_, 640, 430, "确认退出本局？", 26, kAccent);
    line(confirmation_, 640, 370, "离开后两人的冒险都会中断，无法继续本局。", 19);
    button(confirmation_, 509, 295, 209, "继续游戏", [this] {
        confirmation_->removeFromParent();
        confirmation_ = nullptr;
    });
    button(confirmation_, 771, 295, 209, "退出本局", [this] { returnToMenu(); }, kDanger);
}

void CoopScene::returnToMenu() {
    if (leaving_)
        return;
    leaving_ = true;
    Director::getInstance()->replaceScene(MainMenuScene::createScene());
}
