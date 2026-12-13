#include "ui/UnitPieceWidget.h"

#include <algorithm>
#include <cmath>
#include <new>
#include <string>
#include <utility>
#include <vector>

#include "services/GameSettings.h"
#include "ui/Bar.h"
#include "ui/Theme.h"

namespace sbireui {
namespace {

constexpr float kPi = 3.1415926535f;
constexpr float kBaseWidth = 104.0f;
constexpr float kBaseHeight = 62.0f;
constexpr float kStandeeSlotY = 6.0f;
constexpr float kNormalStandeeHeight = 134.0f;
constexpr float kBossStandeeHeight = 154.0f;
constexpr float kMaxStandeeWidth = 122.0f;
constexpr float kMinAnimDuration = 0.03f;

std::vector<cocos2d::Vec2> makeEllipsePoints(float cx, float cy, float rx, float ry, int segments) {
    std::vector<cocos2d::Vec2> pts;
    pts.reserve(static_cast<std::size_t>(segments));
    for (int i = 0; i < segments; ++i) {
        const float angle = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(segments);
        pts.emplace_back(cx + std::cos(angle) * rx, cy + std::sin(angle) * ry);
    }
    return pts;
}

cocos2d::Color4B intentColor(sbire::IntentKind kind) {
    switch (kind) {
        case sbire::IntentKind::Attack:
            return cocos2d::Color4B(244, 122, 102, 255);
        case sbire::IntentKind::AttackDefend:
            return cocos2d::Color4B(246, 158, 92, 255);
        case sbire::IntentKind::Defend:
            return cocos2d::Color4B(118, 182, 240, 255);
        case sbire::IntentKind::Buff:
            return cocos2d::Color4B(246, 198, 94, 255);
        case sbire::IntentKind::Debuff:
            return cocos2d::Color4B(162, 224, 104, 255);
        case sbire::IntentKind::Heal:
            return cocos2d::Color4B(116, 224, 148, 255);
        case sbire::IntentKind::Unknown:
            break;
    }
    return kMuted;
}

std::string intentPrefix(sbire::IntentKind kind) {
    switch (kind) {
        case sbire::IntentKind::Attack:
            return "【攻】";
        case sbire::IntentKind::AttackDefend:
            return "【攻守】";
        case sbire::IntentKind::Defend:
            return "【盾】";
        case sbire::IntentKind::Buff:
            return "【强】";
        case sbire::IntentKind::Debuff:
            return "【毒】";
        case sbire::IntentKind::Heal:
            return "【愈】";
        case sbire::IntentKind::Unknown:
            break;
    }
    return "";
}

cocos2d::Color3B lerpColor3B(const cocos2d::Color3B& a, const cocos2d::Color3B& b, float t) {
    const float clamped = std::max(0.0f, std::min(1.0f, t));
    return cocos2d::Color3B(
        static_cast<GLubyte>(std::lround(a.r + (b.r - a.r) * clamped)),
        static_cast<GLubyte>(std::lround(a.g + (b.g - a.g) * clamped)),
        static_cast<GLubyte>(std::lround(a.b + (b.b - a.b) * clamped)));
}

float scaledDuration(float baseDuration) {
    return std::max(kMinAnimDuration, baseDuration * GameSettings::instance().battleAnimationScale());
}

void setLabelIfChanged(cocos2d::Label* label, const std::string& text,
                       const cocos2d::Color4B& color) {
    if (label == nullptr) {
        return;
    }
    if (label->getString() != text) {
        label->setString(text);
    }
    if (label->getTextColor() != color) {
        label->setTextColor(color);
    }
}

}  // namespace

UnitPieceWidget* UnitPieceWidget::create(const UnitPieceVisualData& data) {
    auto* widget = new (std::nothrow) UnitPieceWidget();
    if (widget && widget->initWith(data)) {
        widget->autorelease();
        return widget;
    }
    CC_SAFE_DELETE(widget);
    return nullptr;
}

UnitPieceWidget::~UnitPieceWidget() {
    detachHudFromParent();
    CC_SAFE_RELEASE_NULL(hudRoot_);
}

bool UnitPieceWidget::initWith(const UnitPieceVisualData& data) {
    if (!cocos2d::Node::init()) {
        return false;
    }

    data_ = data;
    wasAlive_ = data.alive;
    setCascadeOpacityEnabled(true);

    // 根据单位 ID 哈希初始化呼吸相位，避免全体立牌完全同步摆动。
    std::size_t hashVal = 0;
    for (char ch : data.id) {
        hashVal = hashVal * 131u + static_cast<unsigned char>(ch);
    }
    idleBreathPhase_ = static_cast<float>(hashVal % 628u) * 0.01f;

    buildShadowAndTargetRing();
    buildBaseVisual();
    buildStandeeVisual();
    buildHudNode();

    if (!data_.alive) {
        setDeadImmediate();
    } else {
        refreshHudVisual();
        refreshHighlightVisual();
    }

    scheduleUpdate();
    return true;
}

void UnitPieceWidget::buildShadowAndTargetRing() {
    shadowNode_ = cocos2d::DrawNode::create();
    const auto shadowPts = makeEllipsePoints(0.0f, -6.0f, baseHalfWidth_ * 1.06f,
                                             baseHalfHeight_ * 1.04f, 32);
    shadowNode_->drawSolidPoly(shadowPts.data(), static_cast<unsigned int>(shadowPts.size()),
                               cocos2d::Color4F(0.03f, 0.02f, 0.05f, 0.42f));
    addChild(shadowNode_, 0);

    targetRing_ = cocos2d::DrawNode::create();
    targetRing_->setVisible(false);
    addChild(targetRing_, 1);
}

void UnitPieceWidget::buildBaseVisual() {
    baseContainer_ = cocos2d::Node::create();
    addChild(baseContainer_, 2);

    cocos2d::Sprite* baseSprite = nullptr;
    if (!data_.baseImagePath.empty()) {
        baseSprite = cocos2d::Sprite::create(data_.baseImagePath);
    }

    if (baseSprite != nullptr) {
        const cocos2d::Size raw = baseSprite->getContentSize();
        if (raw.width > 0.0f && raw.height > 0.0f) {
            const float sx = kBaseWidth / raw.width;
            const float sy = kBaseHeight / raw.height;
            const float uniform = std::min(sx, sy);
            baseSprite->setScale(uniform);
            baseHalfWidth_ = raw.width * uniform * 0.46f;
            baseHalfHeight_ = raw.height * uniform * 0.42f;
        }
        baseSprite->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
        baseSprite->setPosition(cocos2d::Vec2(0.0f, 0.0f));
        baseContainer_->addChild(baseSprite);
        return;
    }

    // 贴图缺失时的程序化椭圆厚度底座兜底：己方白色底座，敌方红色底座。
    auto* draw = cocos2d::DrawNode::create();
    const float rx = kBaseWidth * 0.48f;
    const float ry = kBaseHeight * 0.44f;
    baseHalfWidth_ = rx;
    baseHalfHeight_ = ry;

    const cocos2d::Color4F rimCol =
        data_.isAlly ? cocos2d::Color4F(0.70f, 0.72f, 0.78f, 1.0f)
                     : cocos2d::Color4F(0.52f, 0.13f, 0.15f, 1.0f);
    const cocos2d::Color4F topCol =
        data_.isAlly ? cocos2d::Color4F(0.95f, 0.94f, 0.91f, 1.0f)
                     : cocos2d::Color4F(0.84f, 0.25f, 0.25f, 1.0f);
    const cocos2d::Color4F innerCol =
        data_.isAlly ? cocos2d::Color4F(0.86f, 0.87f, 0.91f, 1.0f)
                     : cocos2d::Color4F(0.72f, 0.19f, 0.21f, 1.0f);
    const cocos2d::Color4F borderCol =
        data_.isAlly ? cocos2d::Color4F(1.0f, 1.0f, 1.0f, 0.85f)
                     : cocos2d::Color4F(0.98f, 0.56f, 0.52f, 0.85f);

    const auto rimPts = makeEllipsePoints(0.0f, -6.0f, rx, ry, 36);
    draw->drawSolidPoly(rimPts.data(), static_cast<unsigned int>(rimPts.size()), rimCol);

    const auto topPts = makeEllipsePoints(0.0f, 0.0f, rx, ry, 36);
    draw->drawSolidPoly(topPts.data(), static_cast<unsigned int>(topPts.size()), topCol);
    draw->drawPoly(topPts.data(), static_cast<unsigned int>(topPts.size()), true, borderCol);

    const auto innerPts = makeEllipsePoints(0.0f, 0.0f, rx * 0.76f, ry * 0.76f, 32);
    draw->drawSolidPoly(innerPts.data(), static_cast<unsigned int>(innerPts.size()), innerCol);

    // 中心纸片插槽线
    draw->drawSolidRect(cocos2d::Vec2(-20.0f, 1.0f), cocos2d::Vec2(20.0f, 5.0f),
                        cocos2d::Color4F(0.14f, 0.11f, 0.16f, 0.80f));

    baseContainer_->addChild(draw);
}

void UnitPieceWidget::buildStandeeVisual() {
    standeePivot_ = cocos2d::Node::create();
    standeePivot_->setPosition(cocos2d::Vec2(0.0f, kStandeeSlotY));
    standeePivot_->setCascadeOpacityEnabled(true);
    addChild(standeePivot_, 5);

    const float targetHeight = data_.isBoss ? kBossStandeeHeight : kNormalStandeeHeight;

    if (!data_.standeeImagePath.empty()) {
        standeeSprite_ = cocos2d::Sprite::create(data_.standeeImagePath);
    }

    if (standeeSprite_ != nullptr) {
        const cocos2d::Size raw = standeeSprite_->getContentSize();
        if (raw.width > 0.0f && raw.height > 0.0f) {
            const float scaleByH = targetHeight / raw.height;
            const float scaleByW = kMaxStandeeWidth / raw.width;
            const float scale = std::min(scaleByH, scaleByW);
            standeeSprite_->setScale(scale);
            standeeWidth_ = raw.width * scale;
            standeeHeight_ = raw.height * scale;
        }
        standeeSprite_->setAnchorPoint(cocos2d::Vec2(0.5f, 0.0f));
        standeeSprite_->setPosition(cocos2d::Vec2(0.0f, 0.0f));
        standeePivot_->addChild(standeeSprite_);
        return;
    }

    // 贴图缺失时的程序化纸片立牌占位表现。
    standeeWidth_ = 82.0f;
    standeeHeight_ = targetHeight * 0.88f;
    standeePlaceholder_ = cocos2d::Node::create();
    standeePlaceholder_->setCascadeOpacityEnabled(true);
    standeePivot_->addChild(standeePlaceholder_);

    auto* draw = cocos2d::DrawNode::create();
    const float hw = standeeWidth_ * 0.5f;
    const float h = standeeHeight_;

    // 白色纸片外框轮廓
    const cocos2d::Vec2 outer[6] = {
        cocos2d::Vec2(-hw, 0.0f),
        cocos2d::Vec2(hw, 0.0f),
        cocos2d::Vec2(hw - 4.0f, h * 0.84f),
        cocos2d::Vec2(0.0f, h),
        cocos2d::Vec2(-hw + 4.0f, h * 0.84f),
        cocos2d::Vec2(-hw, 0.0f),
    };
    draw->drawSolidPoly(outer, 5, cocos2d::Color4F(0.95f, 0.93f, 0.88f, 1.0f));

    // 内部角色/敌人色块
    const cocos2d::Color4F bodyCol =
        data_.isAlly ? cocos2d::Color4F(0.24f, 0.34f, 0.52f, 1.0f)
                     : cocos2d::Color4F(0.42f, 0.20f, 0.26f, 1.0f);
    const cocos2d::Vec2 inner[5] = {
        cocos2d::Vec2(-hw + 6.0f, 4.0f),
        cocos2d::Vec2(hw - 6.0f, 4.0f),
        cocos2d::Vec2(hw - 10.0f, h * 0.80f),
        cocos2d::Vec2(0.0f, h - 8.0f),
        cocos2d::Vec2(-hw + 10.0f, h * 0.80f),
    };
    draw->drawSolidPoly(inner, 5, bodyCol);
    standeePlaceholder_->addChild(draw, 0);

    auto* badge = makeLabel(data_.name, 14, kText);
    badge->setWidth(standeeWidth_ - 14.0f);
    badge->setAlignment(cocos2d::TextHAlignment::CENTER);
    badge->setPosition(cocos2d::Vec2(0.0f, h * 0.48f));
    standeePlaceholder_->addChild(badge, 1);
}

void UnitPieceWidget::buildHudNode() {
    hudRoot_ = cocos2d::Node::create();
    hudRoot_->retain();
    hudRoot_->setCascadeOpacityEnabled(true);

    hudWidth_ = 158.0f;
    hudHeight_ = data_.isAlly ? 48.0f : 68.0f;
    hudRoot_->setContentSize(cocos2d::Size(hudWidth_, hudHeight_));
    hudRoot_->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));

    hudBorder_ = cocos2d::LayerColor::create(cocos2d::Color4B(82, 74, 98, 235), hudWidth_ + 4.0f,
                                             hudHeight_ + 4.0f);
    hudBorder_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    hudBorder_->setPosition(cocos2d::Vec2(-2.0f, -2.0f));
    hudRoot_->addChild(hudBorder_, 0);

    hudBg_ = cocos2d::LayerColor::create(cocos2d::Color4B(24, 20, 32, 234), hudWidth_, hudHeight_);
    hudBg_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    hudRoot_->addChild(hudBg_, 1);

    const cocos2d::Color4B stripColor = data_.isAlly ? cocos2d::Color4B(230, 232, 238, 220)
                                                     : cocos2d::Color4B(206, 78, 76, 230);
    hudAccentStrip_ = cocos2d::LayerColor::create(stripColor, hudWidth_, 3.0f);
    hudAccentStrip_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    hudAccentStrip_->setPosition(cocos2d::Vec2(0.0f, hudHeight_ - 3.0f));
    hudRoot_->addChild(hudAccentStrip_, 2);

    if (!data_.isAlly) {
        // 敌方紧凑背板（挂在立牌头顶上方）：意图 + 名称/HP + 血条 + 状态
        hudIntentLabel_ = makeLabel("", 12, kAccent);
        hudIntentLabel_->setWidth(hudWidth_ - 12.0f);
        hudIntentLabel_->setAlignment(cocos2d::TextHAlignment::CENTER);
        hudIntentLabel_->setPosition(cocos2d::Vec2(hudWidth_ * 0.5f, hudHeight_ - 13.0f));
        hudRoot_->addChild(hudIntentLabel_, 3);

        hudNameLabel_ = makeLabel("", 12, kText);
        hudNameLabel_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
        hudNameLabel_->setPosition(cocos2d::Vec2(8.0f, hudHeight_ - 30.0f));
        hudRoot_->addChild(hudNameLabel_, 3);

        hudHpLabel_ = makeLabel("", 11, kText);
        hudHpLabel_->setAnchorPoint(cocos2d::Vec2(1.0f, 0.5f));
        hudHpLabel_->setPosition(cocos2d::Vec2(hudWidth_ - 8.0f, hudHeight_ - 30.0f));
        hudRoot_->addChild(hudHpLabel_, 3);

        hudHpBar_ = Bar::create(hudWidth_ - 16.0f, 8.0f, kDanger);
        hudHpBar_->setPosition(cocos2d::Vec2(hudWidth_ * 0.5f, hudHeight_ - 44.0f));
        hudRoot_->addChild(hudHpBar_, 3);

        hudStatusLabel_ = makeLabel("", 11, kMuted);
        hudStatusLabel_->setPosition(cocos2d::Vec2(hudWidth_ * 0.5f, 10.0f));
        hudRoot_->addChild(hudStatusLabel_, 3);
    } else {
        // 己方紧凑背板（挂在底座前缘下方）：名称/HP + 血条 + 状态
        hudNameLabel_ = makeLabel("", 12, kText);
        hudNameLabel_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
        hudNameLabel_->setPosition(cocos2d::Vec2(8.0f, hudHeight_ - 13.0f));
        hudRoot_->addChild(hudNameLabel_, 3);

        hudHpLabel_ = makeLabel("", 11, kText);
        hudHpLabel_->setAnchorPoint(cocos2d::Vec2(1.0f, 0.5f));
        hudHpLabel_->setPosition(cocos2d::Vec2(hudWidth_ - 8.0f, hudHeight_ - 13.0f));
        hudRoot_->addChild(hudHpLabel_, 3);

        hudHpBar_ = Bar::create(hudWidth_ - 16.0f, 8.0f, kHeal);
        hudHpBar_->setPosition(cocos2d::Vec2(hudWidth_ * 0.5f, hudHeight_ - 27.0f));
        hudRoot_->addChild(hudHpBar_, 3);

        hudStatusLabel_ = makeLabel("", 11, kMuted);
        hudStatusLabel_->setPosition(cocos2d::Vec2(hudWidth_ * 0.5f, 9.0f));
        hudRoot_->addChild(hudStatusLabel_, 3);
    }
}

void UnitPieceWidget::detachHudFromParent() {
    if (hudRoot_ != nullptr && hudRoot_->getParent() != nullptr) {
        hudRoot_->removeFromParent();
    }
}

cocos2d::Size UnitPieceWidget::hudPlateSize() const {
    return cocos2d::Size(hudWidth_ * hudScale_, hudHeight_ * hudScale_);
}

void UnitPieceWidget::setHomeWorldPos(const cocos2d::Vec2& worldPos) {
    homeWorldPos_ = worldPos;
    if (!lungeAnim_.active) {
        currentWorldPos_ = worldPos;
    }
}

void UnitPieceWidget::setBaseHudScale(float scale) {
    hudScale_ = std::max(0.78f, std::min(1.0f, scale));
    if (hudRoot_ != nullptr) {
        hudRoot_->setScale(hudScale_);
    }
}

void UnitPieceWidget::updateData(const UnitPieceVisualData& data, bool animateStateChanges) {
    const bool prevAlive = wasAlive_;
    data_ = data;
    wasAlive_ = data.alive;

    refreshHudVisual();

    if (prevAlive && !data_.alive) {
        targetable_ = false;
        hovered_ = false;
        pressed_ = false;
        if (animateStateChanges) {
            playDeathAnimation();
        } else {
            setDeadImmediate();
        }
    } else if (!data_.alive) {
        targetable_ = false;
        refreshHighlightVisual();
    } else {
        refreshHighlightVisual();
    }
}

void UnitPieceWidget::refreshHudVisual() {
    if (hudRoot_ == nullptr) {
        return;
    }

    const bool alive = data_.alive;
    setLabelIfChanged(hudNameLabel_, data_.name, alive ? kText : kMuted);
    setLabelIfChanged(hudHpLabel_, std::to_string(data_.hp) + "/" + std::to_string(data_.maxHp),
                      alive ? kText : kMuted);
    if (hudHpBar_ != nullptr) {
        const float ratio = data_.maxHp > 0
                                ? static_cast<float>(data_.hp) / static_cast<float>(data_.maxHp)
                                : 0.0f;
        hudHpBar_->setRatio(ratio);
    }

    if (hudIntentLabel_ != nullptr) {
        if (alive) {
            const std::string text = data_.intentText.empty()
                                         ? "—"
                                         : (intentPrefix(data_.intentKind) + data_.intentText);
            setLabelIfChanged(hudIntentLabel_, text, intentColor(data_.intentKind));
        } else {
            setLabelIfChanged(hudIntentLabel_, "已倒下", kMuted);
        }
    }

    if (hudStatusLabel_ != nullptr) {
        if (!alive) {
            setLabelIfChanged(hudStatusLabel_, "已阵亡", kMuted);
        } else {
            std::string status;
            if (data_.block > 0) {
                status += "盾 " + std::to_string(data_.block);
            }
            if (data_.poison > 0) {
                if (!status.empty()) {
                    status += "  ";
                }
                status += "毒 " + std::to_string(data_.poison);
            }
            if (data_.strength != 0) {
                if (!status.empty()) {
                    status += "  ";
                }
                status += "力 " + std::to_string(data_.strength);
            }
            cocos2d::Color4B statusCol = kAccent;
            if (status.empty()) {
                status = "无附加状态";
                statusCol = kMuted;
            } else if (data_.poison > 0 && data_.block == 0) {
                statusCol = kPoison;
            } else if (data_.block > 0) {
                statusCol = kBlock;
            }
            setLabelIfChanged(hudStatusLabel_, status, statusCol);
        }
    }

    const GLubyte targetOpacity = alive ? 255 : 155;
    if (hudRoot_->getOpacity() != targetOpacity) {
        hudRoot_->setOpacity(targetOpacity);
    }
}

void UnitPieceWidget::setTargetable(bool targetable) {
    targetable_ = targetable && data_.alive;
    refreshHighlightVisual();
}

void UnitPieceWidget::setHovered(bool hovered) {
    if (hovered_ == hovered) {
        return;
    }
    hovered_ = hovered && data_.alive;
    refreshHighlightVisual();
}

void UnitPieceWidget::setPressed(bool pressed) {
    if (pressed_ == pressed) {
        return;
    }
    pressed_ = pressed && data_.alive;
    refreshHighlightVisual();
}

void UnitPieceWidget::drawTargetRing(const cocos2d::Color4F& color, float lineWidth) {
    if (targetRing_ == nullptr) {
        return;
    }
    targetRing_->clear();
    const float rx = baseHalfWidth_ * 1.18f;
    const float ry = baseHalfHeight_ * 1.18f;
    const auto outerPts = makeEllipsePoints(0.0f, 0.0f, rx, ry, 40);
    targetRing_->drawPoly(outerPts.data(), static_cast<unsigned int>(outerPts.size()), true, color);

    // 双环增强可见度
    const auto innerPts = makeEllipsePoints(0.0f, 0.0f, rx - lineWidth, ry - lineWidth * 0.6f, 40);
    targetRing_->drawPoly(innerPts.data(), static_cast<unsigned int>(innerPts.size()), true,
                          cocos2d::Color4F(color.r, color.g, color.b, color.a * 0.65f));
}

void UnitPieceWidget::refreshHighlightVisual() {
    int ringStyle = 0;
    if (data_.alive) {
        if (pressed_) {
            ringStyle = 4;
        } else if (hovered_ && targetable_) {
            ringStyle = 3;
        } else if (targetable_) {
            ringStyle = 2;
        } else if (hovered_) {
            ringStyle = 1;
        }
    }

    if (ringStyle != lastRingStyle_) {
        lastRingStyle_ = ringStyle;
        if (targetRing_ != nullptr) {
            targetRing_->setVisible(ringStyle > 0);
            if (ringStyle == 4) {
                drawTargetRing(cocos2d::Color4F(0.98f, 0.42f, 0.34f, 0.96f), 4.0f);
            } else if (ringStyle == 3) {
                drawTargetRing(cocos2d::Color4F(1.0f, 0.84f, 0.40f, 1.0f), 4.0f);
            } else if (ringStyle == 2) {
                drawTargetRing(cocos2d::Color4F(0.95f, 0.72f, 0.34f, 0.88f), 3.0f);
            } else if (ringStyle == 1) {
                drawTargetRing(cocos2d::Color4F(0.76f, 0.86f, 0.98f, 0.65f), 2.5f);
            }
        }
    }

    if (hudBorder_ != nullptr) {
        if (pressed_) {
            hudBorder_->setColor(cocos2d::Color3B(kDanger.r, kDanger.g, kDanger.b));
        } else if (hovered_ || targetable_) {
            hudBorder_->setColor(cocos2d::Color3B(kAccent.r, kAccent.g, kAccent.b));
        } else {
            hudBorder_->setColor(cocos2d::Color3B(82, 74, 98));
        }
    }
}

void UnitPieceWidget::applyStandeeColor(const cocos2d::Color3B& color) {
    if (hasAppliedTint_ && lastAppliedTint_ == color) {
        return;
    }
    hasAppliedTint_ = true;
    lastAppliedTint_ = color;
    if (standeeSprite_ != nullptr) {
        standeeSprite_->setColor(color);
    }
    if (standeePlaceholder_ != nullptr) {
        standeePlaceholder_->setColor(color);
    }
}

bool UnitPieceWidget::hitTestBoardPoint(const cocos2d::Vec2& boardLocalPoint) const {
    if (!data_.alive) {
        return false;
    }
    const float scale = getScale();
    if (scale <= 0.01f) {
        return false;
    }
    const cocos2d::Vec2 pos = getPosition();
    const cocos2d::Vec2 local((boardLocalPoint.x - pos.x) / scale,
                              (boardLocalPoint.y - pos.y) / scale);

    // 1. 底座椭圆命中区
    const float rx = baseHalfWidth_ * 1.10f;
    const float ry = baseHalfHeight_ * 1.15f;
    const float ex = local.x / rx;
    const float ey = local.y / ry;
    if (ex * ex + ey * ey <= 1.0f) {
        return true;
    }

    // 2. 纸片立牌矩形命中区
    const float halfW = std::max(standeeWidth_ * 0.52f, 40.0f);
    if (local.x >= -halfW && local.x <= halfW && local.y >= 0.0f &&
        local.y <= standeeHeight_ + kStandeeSlotY + 6.0f) {
        return true;
    }
    return false;
}

void UnitPieceWidget::playPaperSpin(int halfTurns, float baseDuration, float delay) {
    if (!data_.alive) {
        return;
    }
    spinAnim_.active = true;
    spinAnim_.delay = std::max(0.0f, delay);
    spinAnim_.elapsed = 0.0f;
    spinAnim_.duration = scaledDuration(baseDuration);
    spinAnim_.halfTurns = std::max(1, halfTurns);
}

void UnitPieceWidget::playLungeTo(const cocos2d::Vec2& targetWorldPos, float baseDuration,
                                  float approachRatio, float delay) {
    if (!data_.alive) {
        return;
    }
    lungeAnim_.active = true;
    lungeAnim_.delay = std::max(0.0f, delay);
    lungeAnim_.elapsed = 0.0f;
    lungeAnim_.duration = scaledDuration(baseDuration);
    lungeAnim_.startWorld = homeWorldPos_;
    const float clampedRatio = std::max(0.15f, std::min(0.85f, approachRatio));
    lungeAnim_.peakWorld = homeWorldPos_ + (targetWorldPos - homeWorldPos_) * clampedRatio;
}

void UnitPieceWidget::playHitShake(const cocos2d::Color3B& flashColor, float baseDuration,
                                   float intensity, float delay) {
    shakeAnim_.active = true;
    shakeAnim_.delay = std::max(0.0f, delay);
    shakeAnim_.elapsed = 0.0f;
    shakeAnim_.duration = scaledDuration(baseDuration);
    shakeAnim_.intensity = intensity;

    playBuffFlash(flashColor, baseDuration * 0.85f, delay);
}

void UnitPieceWidget::playBuffFlash(const cocos2d::Color3B& flashColor, float baseDuration,
                                    float delay) {
    flashAnim_.active = true;
    flashAnim_.delay = std::max(0.0f, delay);
    flashAnim_.elapsed = 0.0f;
    flashAnim_.duration = scaledDuration(baseDuration);
    flashAnim_.color = flashColor;
}

void UnitPieceWidget::playDeathAnimation(float baseDuration) {
    deathAnim_.active = true;
    deathAnim_.elapsed = 0.0f;
    deathAnim_.duration = scaledDuration(baseDuration);
    deathAnim_.targetAngle = data_.isAlly ? -82.0f : 82.0f;
    spinAnim_.active = false;
    lungeAnim_.active = false;
    currentWorldPos_ = homeWorldPos_;
    if (motionSyncCallback_) {
        motionSyncCallback_(this);
    }
    refreshHighlightVisual();
}

void UnitPieceWidget::setDeadImmediate() {
    deathAnim_.active = false;
    spinAnim_.active = false;
    lungeAnim_.active = false;
    shakeAnim_.active = false;
    flashAnim_.active = false;
    if (standeePivot_ != nullptr) {
        standeePivot_->setRotation(data_.isAlly ? -82.0f : 82.0f);
        standeePivot_->setScaleX(1.0f);
        standeePivot_->setScaleY(1.0f);
        standeePivot_->setPosition(cocos2d::Vec2(0.0f, kStandeeSlotY));
    }
    applyStandeeColor(cocos2d::Color3B(112, 108, 118));
    setOpacity(175);
    refreshHudVisual();
    refreshHighlightVisual();
}

void UnitPieceWidget::update(float dt) {
    // 钳制单帧步长，避免偶发系统卡顿一次性吞掉整段纸片动效。
    const float safeDt = std::min(std::max(dt, 0.0f), 1.0f / 30.0f);

    // 目标脉冲环呼吸动效
    if (targetRing_ != nullptr && targetRing_->isVisible()) {
        ringPulsePhase_ += safeDt * 4.8f;
        const float pulse = 1.0f + 0.055f * std::sin(ringPulsePhase_);
        targetRing_->setScale(pulse);
    }

    float pivotOffsetX = 0.0f;
    float pivotOffsetY = kStandeeSlotY;
    float pivotScaleX = 1.0f;
    float pivotScaleY = 1.0f;

    // 存活时的轻微纸片呼吸感
    if (data_.alive) {
        idleBreathPhase_ += safeDt * 2.3f;
        pivotScaleY = 1.0f + 0.012f * std::sin(idleBreathPhase_);
    }

    // 1. 地面前冲平移 + 轻微跃起
    if (lungeAnim_.active) {
        if (lungeAnim_.delay > 0.0f) {
            lungeAnim_.delay -= safeDt;
        } else {
            lungeAnim_.elapsed += safeDt;
            const float progress = std::min(1.0f, lungeAnim_.elapsed / lungeAnim_.duration);
            float moveT = 0.0f;
            float hop = 0.0f;
            if (progress < 0.42f) {
                // 快速前冲
                const float u = progress / 0.42f;
                moveT = 1.0f - (1.0f - u) * (1.0f - u) * (1.0f - u);
                hop = std::sin(u * kPi) * 14.0f;
            } else if (progress < 0.56f) {
                // 命中瞬间短暂停顿
                moveT = 1.0f;
                hop = 4.0f;
            } else {
                // 平滑回位
                const float u = (progress - 0.56f) / 0.44f;
                const float ease = u * u * (3.0f - 2.0f * u);
                moveT = 1.0f - ease;
                hop = std::sin((1.0f - u) * kPi) * 8.0f;
            }

            currentWorldPos_ =
                lungeAnim_.startWorld + (lungeAnim_.peakWorld - lungeAnim_.startWorld) * moveT;
            pivotOffsetY += hop;

            if (motionSyncCallback_) {
                motionSyncCallback_(this);
            }

            if (progress >= 1.0f) {
                lungeAnim_.active = false;
                currentWorldPos_ = homeWorldPos_;
                if (motionSyncCallback_) {
                    motionSyncCallback_(this);
                }
            }
        }
    }

    // 2. 纸片绕竖直中轴自转（cos 平滑 scaleX，完全兼容 2D localZOrder 遮挡与透明度）
    if (spinAnim_.active) {
        if (spinAnim_.delay > 0.0f) {
            spinAnim_.delay -= safeDt;
        } else {
            spinAnim_.elapsed += safeDt;
            const float progress = std::min(1.0f, spinAnim_.elapsed / spinAnim_.duration);
            // Smoothstep 缓动让起止旋转更有纸片惯性感
            const float eased = progress * progress * (3.0f - 2.0f * progress);
            const float angle = eased * kPi * static_cast<float>(spinAnim_.halfTurns);
            float sx = std::cos(angle);
            if (std::fabs(sx) < 0.06f) {
                sx = sx >= 0.0f ? 0.06f : -0.06f;
            }
            pivotScaleX = sx;
            pivotOffsetY += std::sin(progress * kPi) * 10.0f;

            if (progress >= 1.0f) {
                spinAnim_.active = false;
                pivotScaleX = 1.0f;
            }
        }
    }

    // 3. 受击高频水平抖动
    if (shakeAnim_.active) {
        if (shakeAnim_.delay > 0.0f) {
            shakeAnim_.delay -= safeDt;
        } else {
            shakeAnim_.elapsed += safeDt;
            const float progress = std::min(1.0f, shakeAnim_.elapsed / shakeAnim_.duration);
            const float decay = 1.0f - progress;
            pivotOffsetX += std::sin(progress * kPi * 9.0f) * shakeAnim_.intensity * decay;
            if (progress >= 1.0f) {
                shakeAnim_.active = false;
            }
        }
    }

    // 4. 阵亡倾倒并变暗灰化
    cocos2d::Color3B baseTint = data_.alive ? cocos2d::Color3B::WHITE
                                            : cocos2d::Color3B(112, 108, 118);
    if (deathAnim_.active) {
        deathAnim_.elapsed += safeDt;
        const float progress = std::min(1.0f, deathAnim_.elapsed / deathAnim_.duration);
        const float ease = 1.0f - (1.0f - progress) * (1.0f - progress);
        if (standeePivot_ != nullptr) {
            standeePivot_->setRotation(deathAnim_.targetAngle * ease);
        }
        baseTint = lerpColor3B(cocos2d::Color3B::WHITE, cocos2d::Color3B(112, 108, 118), ease);
        setOpacity(static_cast<GLubyte>(std::lround(255.0f - 80.0f * ease)));
        if (progress >= 1.0f) {
            deathAnim_.active = false;
        }
    }

    // 5. 闪红 / 闪白 / 增益闪色
    cocos2d::Color3B finalTint = baseTint;
    if (flashAnim_.active) {
        if (flashAnim_.delay > 0.0f) {
            flashAnim_.delay -= safeDt;
        } else {
            flashAnim_.elapsed += safeDt;
            const float progress = std::min(1.0f, flashAnim_.elapsed / flashAnim_.duration);
            const float weight = std::sin(progress * kPi);
            finalTint = lerpColor3B(baseTint, flashAnim_.color, weight);
            if (progress >= 1.0f) {
                flashAnim_.active = false;
                finalTint = baseTint;
            }
        }
    }

    if (standeePivot_ != nullptr) {
        standeePivot_->setPosition(cocos2d::Vec2(pivotOffsetX, pivotOffsetY));
        standeePivot_->setScaleX(pivotScaleX);
        standeePivot_->setScaleY(pivotScaleY);
    }
    applyStandeeColor(finalTint);
}

}  // namespace sbireui
