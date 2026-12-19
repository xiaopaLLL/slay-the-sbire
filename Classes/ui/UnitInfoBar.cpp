#include "ui/UnitInfoBar.h"

#include "ui/Bar.h"
#include "ui/Theme.h"

namespace sbireui {
using namespace cocos2d;

UnitInfoBar* UnitInfoBar::create(const UnitViewData& data) {
    auto* bar = new (std::nothrow) UnitInfoBar();
    if (bar && bar->init()) {
        bar->autorelease();
        bar->build(data.isAlly);
        bar->refresh(data);
        return bar;
    }
    CC_SAFE_DELETE(bar);
    return nullptr;
}

void UnitInfoBar::build(bool ally) {
    const float width = 158;
    const float height = ally ? 48.0f : 68.0f;
    setContentSize(Size(width, height));
    setAnchorPoint(Vec2(0.5f, 0));
    setCascadeOpacityEnabled(true);

    border_ = LayerColor::create(Color4B(82, 74, 98, 235), width + 4, height + 4);
    border_->setPosition(-2, -2);
    addChild(border_);
    addChild(LayerColor::create(Color4B(24, 20, 32, 234), width, height));

    auto* strip = LayerColor::create(ally ? kText : kDanger, width, 3);
    strip->setPosition(0, height - 3);
    addChild(strip);

    // 从下往上排列，共用状态、血条和名称三行。
    status_ = makeLabel("", 11);
    status_->setPosition(width / 2, 9);
    addChild(status_);

    hpBar_ = Bar::create(width - 16, 8, ally ? kHeal : kDanger);
    hpBar_->setPosition(width / 2, 22);
    addChild(hpBar_);

    name_ = makeLabel("", 12);
    name_->setAnchorPoint(Vec2(0, 0.5f));
    name_->setPosition(8, 36);
    addChild(name_);

    hp_ = makeLabel("", 11);
    hp_->setAnchorPoint(Vec2(1, 0.5f));
    hp_->setPosition(width - 8, 36);
    addChild(hp_);

    if (!ally) {
        intent_ = makeLabel("", 12);
        intent_->setPosition(width / 2, 55);
        addChild(intent_);
    }
}

void UnitInfoBar::refresh(const UnitViewData& data) {
    setOpacity(data.alive ? 255 : 155);
    name_->setString(data.name);
    hp_->setString(std::to_string(data.hp) + "/" + std::to_string(data.maxHp));
    hpBar_->setRatio(data.maxHp > 0 ? float(data.hp) / data.maxHp : 0);
    showStatus(data);
    if (intent_) showIntent(data);
}

void UnitInfoBar::showStatus(const UnitViewData& data) {
    std::string text;
    Color4B color = kMuted;
    if (!data.alive) {
        text = data.isAlly && data.id != "player" ? "已倒下 · 旁观" : "已阵亡";
    } else {
        if (data.block > 0) text += "盾 " + std::to_string(data.block);
        if (data.poison > 0) text += "  毒 " + std::to_string(data.poison);
        if (data.strength != 0) text += "  力 " + std::to_string(data.strength);
        if (text.empty()) text = "无附加状态";
        if (data.block > 0) color = kBlock;
        else if (data.poison > 0) color = kPoison;
        else if (data.strength != 0) color = kAccent;
    }
    status_->setString(text);
    status_->setTextColor(color);
}

void UnitInfoBar::showIntent(const UnitViewData& data) {
    using sbire::IntentKind;
    std::string prefix;
    Color4B color = kMuted;
    if (data.alive) {
        switch (data.intentKind) {
            case IntentKind::Attack:       prefix = "【攻】"; color = kDanger; break;
            case IntentKind::AttackDefend: prefix = "【攻守】"; color = kAccent; break;
            case IntentKind::Defend:       prefix = "【盾】"; color = kBlock; break;
            case IntentKind::Buff:         prefix = "【强】"; color = kAccent; break;
            case IntentKind::Debuff:       prefix = "【毒】"; color = kPoison; break;
            case IntentKind::Heal:         prefix = "【愈】"; color = kHeal; break;
            case IntentKind::Unknown: break;
        }
    }
    intent_->setString(data.alive ? prefix + data.intentText : "已倒下");
    intent_->setTextColor(color);
    // 较长的意图缩小到一行内，不挡住下面的血量。
    float width = intent_->getContentSize().width;
    intent_->setScale(width > 146 ? 146 / width : 1);
}

void UnitInfoBar::setHighlighted(bool highlighted) {
    border_->setColor(highlighted ? Color3B(kAccent) : Color3B(82, 74, 98));
}
}  // namespace sbireui
