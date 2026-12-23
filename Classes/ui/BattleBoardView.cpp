#include "ui/BattleBoardView.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <new>
#include "ui/Theme.h"
#include "ui/UnitWidget.h"

namespace sbireui {
BattleBoardView* BattleBoardView::create(float width, float height) {
    auto* view = new (std::nothrow) BattleBoardView();
    if (view && view->initWithSize(width, height)) {
        view->autorelease();
        return view;
    }
    CC_SAFE_DELETE(view);
    return nullptr;
}

bool BattleBoardView::initWithSize(float width, float height) {
    if (!cocos2d::Node::init()) {
        return false;
    }

    setContentSize(cocos2d::Size(width, height));
    setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));

    drawParallelogramBoard();
    registerInputListeners();
    return true;
}

// 菱形地砖只负责背景绘制，棋子位置直接按棋盘宽高计算。
void BattleBoardView::drawParallelogramBoard() {
    auto* draw = cocos2d::DrawNode::create();
    addChild(draw);
    auto worldToScreen = [this](cocos2d::Vec2 grid) {
        return cocos2d::Vec2(getContentSize().width * 0.5f + grid.x * 88,
                             getContentSize().height * 0.415f + grid.y * 50.8f);
    };

    // 舞台中央柔和的地面氛围光晕（贴合斜视压扁比）。
    const cocos2d::Vec2 centerScreen = worldToScreen(cocos2d::Vec2(0.0f, 0.15f));
    std::vector<cocos2d::Vec2> outerGlow;
    for (int i = 0; i < 32; ++i) {
        float angle = i * 2 * 3.141593f / 32;
        outerGlow.emplace_back(centerScreen.x + 460 * std::cos(angle), centerScreen.y + 156 * std::sin(angle));
    }
    draw->drawSolidPoly(outerGlow.data(), static_cast<unsigned int>(outerGlow.size()),
                        cocos2d::Color4F(0.26f, 0.21f, 0.36f, 0.24f));

    // 绘制宽横幅 60°/120° 平行四边形（斜向菱形）棋盘地格。
    // 世界坐标基向量 e1 = (+step, +step) 与 e2 = (-step, +step)，
    // 经线性仿射投影 (S, S * tan30°) 后，在屏幕上严格构成 30° / 150° 边线、内角 60°/120° 的菱形格。
    constexpr float kStep = 0.90f;
    constexpr int kMinU = -9;
    constexpr int kMaxU = 9;
    constexpr int kMinV = -9;
    constexpr int kMaxV = 9;

    const float halfFadeW = getContentSize().width * 0.485f;
    const float halfFadeH = 158.0f;
    const float fadeCenterY = getContentSize().height * 0.415f + 16.0f;

    for (int u = kMinU; u <= kMaxU; ++u) {
        for (int v = kMinV; v <= kMaxV; ++v) {
            const float cu = static_cast<float>(u) + 0.5f;
            const float cv = static_cast<float>(v) + 0.5f;
            const cocos2d::Vec2 centerWorld((cu - cv) * kStep, (cu + cv) * kStep);
            const cocos2d::Vec2 centerScr = worldToScreen(centerWorld);

            // 使用柔和椭圆边界裁切并淡出，充分利用 1280px 宽度同时边缘自然过渡。
            const float nx = (centerScr.x - getContentSize().width * 0.5f) / halfFadeW;
            const float ny = (centerScr.y - fadeCenterY) / halfFadeH;
            const float distSq = nx * nx + ny * ny;
            if (distSq > 1.08f) {
                continue;
            }
            const float fade = cocos2d::clampf(1.0f - (distSq - 0.52f) / 0.56f, 0.0f, 1.0f);
            if (fade <= 0.02f) {
                continue;
            }

            const auto toVert = [worldToScreen, kStep](float gu, float gv) {
                return worldToScreen(cocos2d::Vec2((gu - gv) * kStep, (gu + gv) * kStep));
            };
            const cocos2d::Vec2 verts[4] = {
                toVert(static_cast<float>(u), static_cast<float>(v)),
                toVert(static_cast<float>(u + 1), static_cast<float>(v)),
                toVert(static_cast<float>(u + 1), static_cast<float>(v + 1)),
                toVert(static_cast<float>(u), static_cast<float>(v + 1)),
            };

            const bool checker = ((u + v) & 1) == 0;
            const cocos2d::Color4F fillColor =
                checker ? cocos2d::Color4F(0.18f, 0.15f, 0.24f, 0.46f * fade)
                        : cocos2d::Color4F(0.14f, 0.12f, 0.19f, 0.36f * fade);
            const cocos2d::Color4F lineColor(0.56f, 0.48f, 0.68f, 0.28f * fade);

            draw->drawSolidPoly(verts, 4, fillColor);
            draw->drawPoly(verts, 4, true, lineColor);
        }
    }

    // 柔和的交锋中线参考光弧，视觉上衔接近景己方与远景敌方。
    const cocos2d::Vec2 leftRef = worldToScreen(cocos2d::Vec2(-4.4f, -0.42f));
    const cocos2d::Vec2 rightRef = worldToScreen(cocos2d::Vec2(4.4f, -0.42f));
    draw->drawSegment(leftRef, rightRef, 1.0f, cocos2d::Color4F(0.92f, 0.70f, 0.38f, 0.14f));
}


void BattleBoardView::refresh(const std::vector<UnitViewData>& units) {
    // 一场战斗内单位顺序固定，阵亡的棋子留在原位。
    if (!pieces_.empty() && pieces_.size() != units.size()) {
        for (auto* piece : pieces_) piece->removeFromParent();
        pieces_.clear();
        hovered_ = nullptr;
        pressed_ = nullptr;
    }
    if (!pieces_.empty()) {
        for (std::size_t i = 0; i < pieces_.size(); ++i) {
            pieces_[i]->refresh(units[i]);
        }
        return;
    }

    int allies = 0;
    for (const auto& unit : units) {
        if (unit.isAlly) ++allies;
    }
    int allyIndex = 0;
    int enemyIndex = 0;
    for (const auto& unit : units) {
        const int count = unit.isAlly ? allies : static_cast<int>(units.size()) - allies;
        const int index = unit.isAlly ? allyIndex++ : enemyIndex++;
        // 双方分居左右，给头顶意图和队友预览各留出位置。阵亡后其他棋子不移动。
        const float x = unit.isAlly ? (allies == 1 ? 0.245f : 0.155f + 0.26f * index)
                                   : (count == 1 ? 0.765f : 0.65f + 0.23f * index);
        const float y = unit.isAlly ? 0.265f : 0.38f;
        auto* piece = UnitWidget::create(unit);
        piece->setPosition(getContentSize().width * x, getContentSize().height * y);
        piece->setScale(unit.isAlly ? 1.06f : 0.92f);
        addChild(piece, unit.isAlly ? 20 : 10);
        pieces_.push_back(piece);
    }
}

UnitWidget* BattleBoardView::player(const std::string& id) const {
    for (auto* piece : pieces_) {
        if (piece->isAlly() && piece->isAlive() && (id.empty() || id == piece->id())) return piece;
    }
    return nullptr;
}

cocos2d::Vec2 BattleBoardView::allyPosition(const std::string& id) const {
    auto* ally = player(id);
    return ally ? ally->getPosition() : cocos2d::Vec2::ZERO;
}

void BattleBoardView::playPlayerAction(sbire::TargetType target, const std::string& targetId,
                                       const std::string& sourceId) {
    auto* attacker = player(sourceId);
    if (!attacker) return;

    if (target == sbire::TargetType::Enemy) {
        // 使用引擎最终结算的目标，前一张牌可能已经击倒了原目标。
        for (auto* enemy : pieces_) {
            if (enemy->id() == targetId && !enemy->isAlly() && enemy->isAlive()) {
                attacker->playAttack(enemy->getPosition());
                return;
            }
        }
        return;
    }

    if (target == sbire::TargetType::AllEnemies) {
        // 此时棋盘仍是结算前的快照，包含本次群攻击倒的敌人。
        cocos2d::Vec2 sum = cocos2d::Vec2::ZERO;
        int count = 0;
        for (auto* enemy : pieces_) {
            if (enemy->isAlly() || !enemy->isAlive()) continue;
            sum += enemy->getPosition();
            ++count;
        }
        if (count > 0) attacker->playAttack(sum / static_cast<float>(count));
    }
    attacker->playSpin();
}

void BattleBoardView::playEnemyAction(const sbire::BattleEvent& event) {
    for (auto* piece : pieces_) {
        if (piece->id() != event.sourceId || piece->isAlly())
            continue;
        cocos2d::Vec2 sum = cocos2d::Vec2::ZERO;
        int count = 0;
        for (const auto& id : event.targets) {
            if (auto* ally = player(id)) {
                sum += ally->getPosition();
                ++count;
            }
        }
        if (count)
            piece->playAttack(sum / static_cast<float>(count));
        else
            piece->playSpin();
        return;
    }
}

void BattleBoardView::setEnemyTargeting(bool enabled) {
    targetingEnabled_ = enabled;
    if (!enabled) pressed_ = nullptr;
    refreshHighlights();
}

// 按下 > 悬停 > 可选。移开鼠标后，可选敌人恢复金色光环。
void BattleBoardView::refreshHighlights() {
    using Highlight = UnitWidget::Highlight;
    for (auto* piece : pieces_) {
        Highlight state = Highlight::None;
        if (targetingEnabled_ && !piece->isAlly()) state = Highlight::Targetable;
        if (piece == hovered_ && (!targetingEnabled_ || !piece->isAlly())) {
            state = piece == pressed_ ? Highlight::Pressed : Highlight::Hovered;
        }
        piece->setHighlight(state);
    }
}

UnitWidget* BattleBoardView::hitTest(const cocos2d::Vec2& point) const {
    for (auto* piece : pieces_) {
        if (targetingEnabled_ && piece->isAlly()) continue;
        if (piece->containsPoint(point)) return piece;
    }
    return nullptr;
}

void BattleBoardView::registerInputListeners() {
    using namespace cocos2d;
    auto* touch = EventListenerTouchOneByOne::create();
    touch->setSwallowTouches(true);
    touch->onTouchBegan = [this](Touch* event, Event*) {
        if (!targetingEnabled_ || pressed_) return false;
        pressed_ = hitTest(convertToNodeSpace(event->getLocation()));
        hovered_ = pressed_;
        refreshHighlights();
        return pressed_ != nullptr;
    };
    touch->onTouchMoved = [this](Touch* event, Event*) {
        hovered_ = hitTest(convertToNodeSpace(event->getLocation()));
        refreshHighlights();
    };
    touch->onTouchCancelled = [this](Touch*, Event*) {
        hovered_ = nullptr;
        pressed_ = nullptr;
        refreshHighlights();
    };
    touch->onTouchEnded = [this](Touch* event, Event*) {
        auto* piece = pressed_;
        pressed_ = nullptr;
        hovered_ = hitTest(convertToNodeSpace(event->getLocation()));
        refreshHighlights();
        if (piece && piece == hovered_ && onEnemyClick) onEnemyClick(piece->id());
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(touch, this);

    auto* mouse = EventListenerMouse::create();
    mouse->onMouseMove = [this](Event* event) {
        auto* move = static_cast<EventMouse*>(event);
        auto* piece = hitTest(convertToNodeSpace({move->getCursorX(), move->getCursorY()}));
        if (piece == hovered_) return;
        hovered_ = piece;
        refreshHighlights();
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
}
}  // namespace sbireui
