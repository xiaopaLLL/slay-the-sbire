#include "ui/UnitWidget.h"

#include <algorithm>
#include <new>
#include "services/GameSettings.h"
#include "services/ResourcePackManager.h"
#include "ui/Theme.h"
#include "ui/UnitInfoBar.h"

namespace sbireui {
using namespace cocos2d;

namespace {
// 棋盘指定的站位对应底座中心。局部坐标从点击矩形的左下角开始。
const Vec2 kBaseCenter(61, 31);
const Vec2 kFeet(61, 37);

float scaledDuration(float seconds) {
    return std::max(0.03f, seconds * GameSettings::instance().battleAnimationScale());
}

void fitSprite(Sprite* sprite, float width, float height) {
    const Size size = sprite->getContentSize();
    sprite->setScale(std::min(width / size.width, height / size.height));
}
}  // namespace

UnitWidget* UnitWidget::create(const UnitViewData& data) {
    auto* widget = new (std::nothrow) UnitWidget();
    if (widget && widget->initWith(data)) {
        widget->autorelease();
        return widget;
    }
    CC_SAFE_DELETE(widget);
    return nullptr;
}

bool UnitWidget::initWith(const UnitViewData& data) {
    if (!Node::init()) return false;
    data_ = data;
    setCascadeOpacityEnabled(true);
    body_ = Node::create();
    body_->setCascadeOpacityEnabled(true);
    addChild(body_);
    createBase();
    createCharacter();
    createInfoBar();
    if (!data.alive) playDeath();
    return true;
}

void UnitWidget::createBase() {
    auto* shadow = DrawNode::create();
    shadow->drawSolidCircle(Vec2(61, 25), 55, 0, 32, 1, 0.55f, Color4F(0, 0, 0, 0.42f));
    body_->addChild(shadow);

    ring_ = DrawNode::create();
    ring_->setPosition(kBaseCenter);
    ring_->setVisible(false);
    body_->addChild(ring_);
    ring_->runAction(RepeatForever::create(Sequence::create(
        ScaleTo::create(0.65f, 1.055f), ScaleTo::create(0.65f, 0.945f), nullptr)));

    if (data_.baseImagePath.empty()) return;
    if (auto* base = Sprite::create(data_.baseImagePath)) {
        fitSprite(base, 104, 62);
        base->setPosition(kBaseCenter);
        body_->addChild(base);
    }
}

void UnitWidget::createCharacter() {
    character_ = Node::create();
    character_->setPosition(kFeet);
    character_->setCascadeColorEnabled(true);
    character_->setCascadeOpacityEnabled(true);
    body_->addChild(character_);

    float height = data_.isBoss ? 174.0f : 148.0f;
    auto* art = data_.standeeImagePath.empty() ? nullptr : Sprite::create(data_.standeeImagePath);
    if (!art) {
        const char* fallback = data_.isAlly ? "images/characters/default.png" : "images/enemies/default.png";
        auto path = ResourcePackManager::instance().resolveImage(fallback);
        if (!path.empty()) art = Sprite::create(path);
    }
    if (art) {
        fitSprite(art, 142, height);
        art->setAnchorPoint(Vec2(0.5f, 0));
        character_->addChild(art);
        // 卡通弹性呼吸缩放，让奶蛙和奶家族成员看起来活蹦乱跳。
        float scale = art->getScale();
        height = art->getContentSize().height * scale;
        art->runAction(RepeatForever::create(Sequence::create(
            ScaleTo::create(0.85f, scale * 1.035f, scale * 0.965f),
            ScaleTo::create(0.85f, scale * 0.985f, scale * 1.035f), nullptr)));
    } else {
        auto* label = makeLabel(data_.name, 18);
        label->setPosition(0, height / 2);
        character_->addChild(label);
    }

    // 点击范围只覆盖底座和立绘，头顶信息栏在矩形外。
    setContentSize(Size(134, kFeet.y + height));
    setAnchorPoint(Vec2(0.5f, kBaseCenter.y / getContentSize().height));
}

void UnitWidget::createInfoBar() {
    infoBar_ = UnitInfoBar::create(data_);
    // 玩家信息放在底座下方，给正后方敌人的立绘留出空间。
    float y = isAlly() ? -infoBar_->getContentSize().height - 8 : getContentSize().height + 8;
    infoBar_->setPosition(kBaseCenter.x, y);
    addChild(infoBar_);
}

bool UnitWidget::containsPoint(const Vec2& boardPoint) const {
    // 点击区域跟随前冲中的底座，信息栏不参与命中检测。
    return isAlive() && getBoundingBox().containsPoint(boardPoint - body_->getPosition() * getScale());
}

void UnitWidget::setHighlight(Highlight state) {
    if (!isAlive()) state = Highlight::None;
    bool visible = state != Highlight::None;
    infoBar_->setHighlighted(visible);
    ring_->setVisible(visible);
    if (!visible) return;

    Color4F color = Color4F::WHITE;
    if (state == Highlight::Targetable) color = Color4F(kAccent);
    if (state == Highlight::Pressed) color = Color4F(kDanger);
    ring_->clear();
    ring_->setLineWidth(2.0f);
    ring_->drawCircle(Vec2::ZERO, 60, 0, 40, false, 1, 0.6f, color);
    ring_->drawCircle(Vec2::ZERO, 57, 0, 40, false, 1, 0.6f, color);
}

void UnitWidget::refresh(const UnitViewData& data) {
    playStateChanges(data_, data);
    data_ = data;
    infoBar_->refresh(data_);
}

// 同一次结算只播放优先级最高的反馈，信息栏始终显示所有数值变化。
void UnitWidget::playStateChanges(const UnitViewData& before, const UnitViewData& after) {
    if (!before.alive) return;
    if (!after.alive) {
        playDeath();
    } else if (after.hp < before.hp || (!after.isAlly && after.block < before.block)) {
        playHit();
    } else if (after.poison > before.poison) {
        playPoison();
    } else if (after.block > before.block) {
        playBlock();
    } else if (after.hp > before.hp || after.strength > before.strength) {
        playBuff();
    }
}

void UnitWidget::playHit() {
    flash(Color3B(255, 108, 96));
    float t = scaledDuration(0.05f);
    character_->runAction(Sequence::create(
        MoveBy::create(t, {7, 0}), MoveBy::create(t, {-14, 0}), MoveBy::create(t, {7, 0}), nullptr));
}

void UnitWidget::playBlock() { flash(Color3B(116, 186, 255)); }
void UnitWidget::playPoison() { flash(Color3B(170, 240, 108)); }
void UnitWidget::playBuff() { flash(Color3B(124, 232, 148)); }

void UnitWidget::playAttack(const Vec2& targetPosition) {
    // 棋盘上的两点之差就是攻击方向。走完距离的 58%，再回到固定站位。
    // body_ 是缩放后的子节点，因此需要把棋盘距离换算成局部距离。
    Vec2 offset = (targetPosition - getPosition()) * (0.58f / getScale());
    body_->stopAllActions();
    body_->runAction(Sequence::create(
        MoveTo::create(scaledDuration(0.14f), offset),
        MoveTo::create(scaledDuration(0.20f), Vec2::ZERO), nullptr));
}

void UnitWidget::playSpin() {
    float t = scaledDuration(0.085f);
    character_->runAction(Sequence::create(
        ScaleTo::create(t, 0.02f, 1), ScaleTo::create(t, -1, 1),
        ScaleTo::create(t, -0.02f, 1), ScaleTo::create(t, 1, 1), nullptr));
}

void UnitWidget::playIntent(const Vec2& targetPosition) {
    using sbire::IntentKind;
    if (data_.intentKind == IntentKind::Attack || data_.intentKind == IntentKind::AttackDefend ||
        data_.intentKind == IntentKind::Debuff) {
        playAttack(targetPosition);
    } else {
        playSpin();
    }
}

void UnitWidget::flash(const cocos2d::Color3B& color) {
    character_->runAction(Sequence::create(
        TintTo::create(scaledDuration(0.06f), color.r, color.g, color.b),
        TintTo::create(scaledDuration(0.20f), 255, 255, 255), nullptr));
}

void UnitWidget::playDeath() {
    setHighlight(Highlight::None);
    for (auto* child : character_->getChildren()) child->stopAllActions();
    body_->stopAllActions();
    body_->setPosition(Vec2::ZERO);
    ring_->stopAllActions();
    character_->stopAllActions();
    character_->setScale(1);
    character_->setPosition(kFeet);
    float t = scaledDuration(0.36f);
    character_->runAction(RotateTo::create(t, data_.isAlly ? -82.0f : 82.0f));
    character_->runAction(TintTo::create(t, 112, 108, 118));
    runAction(FadeTo::create(t, 175));
}

}  // namespace sbireui
