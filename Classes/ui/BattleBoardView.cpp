#include "ui/BattleBoardView.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <new>
#include <utility>

#include "services/ResourcePackManager.h"
#include "ui/Theme.h"
#include "ui/UnitPieceWidget.h"

namespace sbireui {
namespace {

constexpr float kPi = 3.1415926535f;
constexpr float kDegToRad = kPi / 180.0f;

// 固定斜俯视线性仿射投影参数：纵向压扁比 tan(30°) ≈ 0.57735，严格保持平行线平行（无梯形畸变）。
constexpr float kTileScaleX = 88.0f;
constexpr float kIsoSquash = 0.57735027f;  // tan(30°)
constexpr float kTileScaleY = kTileScaleX * kIsoSquash;

// 温和近大远小纵深系数范围。
constexpr float kDepthNearWy = -2.10f;
constexpr float kDepthFarWy = 2.65f;
constexpr float kMaxDepthScale = 1.12f;
constexpr float kMinDepthScale = 0.84f;

// 连续世界坐标安全范围（避免棋子立牌与 HUD 越界）。
constexpr float kSafeMinWx = -5.65f;
constexpr float kSafeMaxWx = 5.65f;
constexpr float kAllyMinWy = -1.95f;
constexpr float kAllyMaxWy = -0.55f;
constexpr float kEnemyMinWy = -0.12f;
constexpr float kEnemyMaxWy = 2.25f;

// 确定性伪随机生成器，用于给扇形散布加入可复现的自然微扰。
class DeterministicRng {
public:
    explicit DeterministicRng(std::uint32_t seed) : state_(seed == 0u ? 0x9E3779B9u : seed) {}

    std::uint32_t nextU32() {
        std::uint32_t x = state_;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state_ = x;
        return x;
    }

    // 返回 [-1.0f, +1.0f] 的确定性浮点数。
    float nextSigned() {
        const float u = static_cast<float>(nextU32() & 0x00FFFFFFu) / static_cast<float>(0x00FFFFFFu);
        return u * 2.0f - 1.0f;
    }

private:
    std::uint32_t state_ = 1u;
};

float clampf(float value, float low, float high) {
    return std::max(low, std::min(high, value));
}

std::vector<cocos2d::Vec2> makeEllipsePts(float cx, float cy, float rx, float ry, int segments) {
    std::vector<cocos2d::Vec2> pts;
    pts.reserve(static_cast<std::size_t>(segments));
    for (int i = 0; i < segments; ++i) {
        const float a = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(segments);
        pts.emplace_back(cx + std::cos(a) * rx, cy + std::sin(a) * ry);
    }
    return pts;
}

}  // namespace

BattleBoardView* BattleBoardView::create(float width, float height) {
    auto* view = new (std::nothrow) BattleBoardView();
    if (view && view->initWithSize(width, height)) {
        view->autorelease();
        return view;
    }
    CC_SAFE_DELETE(view);
    return nullptr;
}

BattleBoardView::~BattleBoardView() {
    clearPieces();
}

bool BattleBoardView::initWithSize(float width, float height) {
    if (!cocos2d::Node::init()) {
        return false;
    }

    boardWidth_ = width;
    boardHeight_ = height;
    worldOriginX_ = width * 0.5f;
    // 原点略低于垂直中点，给向上伸展的纸片立牌与敌方头顶 HUD 留足纵深空间。
    worldOriginY_ = height * 0.415f;

    setContentSize(cocos2d::Size(width, height));
    setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));

    // 严格三层渲染架构：floorLayer_(0) -> pieceLayer_(10) -> hudLayer_(20)
    floorLayer_ = cocos2d::Node::create();
    addChild(floorLayer_, 0);

    pieceLayer_ = cocos2d::Node::create();
    addChild(pieceLayer_, 10);

    hudLayer_ = cocos2d::Node::create();
    addChild(hudLayer_, 20);

    drawParallelogramBoard();
    registerInputListeners();
    return true;
}

cocos2d::Vec2 BattleBoardView::worldToScreen(const cocos2d::Vec2& worldPos) const {
    return cocos2d::Vec2(worldOriginX_ + worldPos.x * kTileScaleX,
                         worldOriginY_ + worldPos.y * kTileScaleY);
}

float BattleBoardView::depthScaleForWorldY(float wy) const {
    const float t = clampf((wy - kDepthNearWy) / (kDepthFarWy - kDepthNearWy), 0.0f, 1.0f);
    return kMaxDepthScale + (kMinDepthScale - kMaxDepthScale) * t;
}

float BattleBoardView::computeCrowdScale(int allyCount, int enemyCount) {
    const int total = std::max(1, allyCount + enemyCount);
    const int maxSide = std::max(1, std::max(allyCount, enemyCount));

    float byTotal = 1.0f;
    if (total <= 4) {
        byTotal = 1.0f;
    } else if (total <= 6) {
        // 5 -> 0.91, 6 -> 0.86
        byTotal = 0.96f - 0.05f * static_cast<float>(total - 4);
    } else if (total <= 9) {
        // 7 -> 0.80, 8 -> 0.77, 9 -> 0.74
        byTotal = 0.83f - 0.03f * static_cast<float>(total - 6);
    } else {
        byTotal = std::max(0.66f, 0.74f - 0.025f * static_cast<float>(total - 9));
    }

    float bySide = 1.0f;
    if (maxSide == 4) {
        bySide = 0.88f;
    } else if (maxSide >= 5) {
        bySide = std::max(0.70f, 0.84f - 0.04f * static_cast<float>(maxSide - 4));
    }

    return std::min(byTotal, bySide);
}

void BattleBoardView::drawParallelogramBoard() {
    if (floorLayer_ == nullptr) {
        return;
    }
    floorLayer_->removeAllChildren();

    auto* draw = cocos2d::DrawNode::create();
    floorLayer_->addChild(draw, 0);

    // 舞台中央柔和的地面氛围光晕（贴合斜视压扁比）。
    const cocos2d::Vec2 centerScreen = worldToScreen(cocos2d::Vec2(0.0f, 0.15f));
    const auto outerGlow = makeEllipsePts(centerScreen.x, centerScreen.y, 460.0f, 156.0f, 32);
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

    const float halfFadeW = boardWidth_ * 0.485f;
    const float halfFadeH = 158.0f;
    const float fadeCenterY = worldOriginY_ + 16.0f;

    for (int u = kMinU; u <= kMaxU; ++u) {
        for (int v = kMinV; v <= kMaxV; ++v) {
            const float cu = static_cast<float>(u) + 0.5f;
            const float cv = static_cast<float>(v) + 0.5f;
            const cocos2d::Vec2 centerWorld((cu - cv) * kStep, (cu + cv) * kStep);
            const cocos2d::Vec2 centerScr = worldToScreen(centerWorld);

            // 使用柔和椭圆边界裁切并淡出，充分利用 1280px 宽度同时边缘自然过渡。
            const float nx = (centerScr.x - worldOriginX_) / halfFadeW;
            const float ny = (centerScr.y - fadeCenterY) / halfFadeH;
            const float distSq = nx * nx + ny * ny;
            if (distSq > 1.08f) {
                continue;
            }
            const float fade = clampf(1.0f - (distSq - 0.52f) / 0.56f, 0.0f, 1.0f);
            if (fade <= 0.02f) {
                continue;
            }

            const auto toVert = [this, kStep](float gu, float gv) {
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

void BattleBoardView::registerInputListeners() {
    auto* touchListener = cocos2d::EventListenerTouchOneByOne::create();
    touchListener->setSwallowTouches(true);
    touchListener->onTouchBegan = [this](cocos2d::Touch* touch, cocos2d::Event*) {
        if (!targetingEnabled_) {
            return false;
        }
        const cocos2d::Vec2 local = convertToNodeSpace(touch->getLocation());
        if (local.x < 0.0f || local.x > boardWidth_ || local.y < 0.0f || local.y > boardHeight_) {
            return false;
        }
        UnitPieceWidget* hit = hitTestEnemyFrontToBack(local);
        if (hit == nullptr) {
            return false;
        }
        pressedEnemyId_ = hit->unitId();
        hit->setPressed(true);
        hoveredUnitId_ = pressedEnemyId_;
        updateHudZOrders();
        return true;
    };

    touchListener->onTouchMoved = [this](cocos2d::Touch* touch, cocos2d::Event*) {
        if (pressedEnemyId_.empty()) {
            return;
        }
        const cocos2d::Vec2 local = convertToNodeSpace(touch->getLocation());
        UnitPieceWidget* pressed = findUnit(pressedEnemyId_);
        if (pressed != nullptr) {
            pressed->setPressed(pressed->hitTestBoardPoint(local));
        }
    };

    touchListener->onTouchEnded = [this](cocos2d::Touch* touch, cocos2d::Event*) {
        if (pressedEnemyId_.empty()) {
            return;
        }
        const std::string targetId = pressedEnemyId_;
        pressedEnemyId_.clear();
        UnitPieceWidget* pressed = findUnit(targetId);
        const cocos2d::Vec2 local = convertToNodeSpace(touch->getLocation());
        const bool stillInside = pressed != nullptr && pressed->hitTestBoardPoint(local);
        if (pressed != nullptr) {
            pressed->setPressed(false);
        }
        if (stillInside && targetingEnabled_ && onEnemyClick_) {
            onEnemyClick_(targetId);
        }
    };

    touchListener->onTouchCancelled = [this](cocos2d::Touch*, cocos2d::Event*) {
        if (!pressedEnemyId_.empty()) {
            if (UnitPieceWidget* pressed = findUnit(pressedEnemyId_)) {
                pressed->setPressed(false);
            }
            pressedEnemyId_.clear();
        }
    };

    cocos2d::Director::getInstance()->getEventDispatcher()->addEventListenerWithSceneGraphPriority(
        touchListener, this);

    // 桌面端鼠标悬停高亮并临时置顶对应单位的 HUD，便于多单位时精准查看。
    auto* mouseListener = cocos2d::EventListenerMouse::create();
    mouseListener->onMouseMove = [this](cocos2d::Event* event) {
        auto* mouseEvent = static_cast<cocos2d::EventMouse*>(event);
        const cocos2d::Vec2 cursor(mouseEvent->getCursorX(), mouseEvent->getCursorY());
        const cocos2d::Vec2 local = convertToNodeSpace(cursor);

        std::string nextHover;
        if (local.x >= 0.0f && local.x <= boardWidth_ && local.y >= 0.0f &&
            local.y <= boardHeight_) {
            UnitPieceWidget* hit = targetingEnabled_ ? hitTestEnemyFrontToBack(local)
                                                     : hitTestAnyUnitFrontToBack(local);
            if (hit != nullptr) {
                nextHover = hit->unitId();
            }
        }

        if (nextHover != hoveredUnitId_) {
            if (!hoveredUnitId_.empty()) {
                if (UnitPieceWidget* prev = findUnit(hoveredUnitId_)) {
                    prev->setHovered(false);
                }
            }
            hoveredUnitId_ = nextHover;
            if (!hoveredUnitId_.empty()) {
                if (UnitPieceWidget* curr = findUnit(hoveredUnitId_)) {
                    curr->setHovered(true);
                }
            }
            updateHudZOrders();
        }
    };
    cocos2d::Director::getInstance()->getEventDispatcher()->addEventListenerWithSceneGraphPriority(
        mouseListener, this);
}

std::vector<BoardUnitPlacement> BattleBoardView::computeFormationLayout(
    const std::vector<AllyUnitData>& allies, const std::vector<EnemyUnitData>& enemies,
    std::uint32_t layoutSeed) const {
    const int allyCount = static_cast<int>(allies.size());
    const int enemyCount = static_cast<int>(enemies.size());
    const float crowd = computeCrowdScale(allyCount, enemyCount);
    DeterministicRng rng(layoutSeed ^ static_cast<std::uint32_t>(allyCount * 31 + enemyCount * 97));

    std::vector<cocos2d::Vec2> allyPos(static_cast<std::size_t>(allyCount));
    std::vector<cocos2d::Vec2> enemyPos(static_cast<std::size_t>(enemyCount));

    // 1. 己方编队（近景侧）：
    // - 1 人位于近景中心锚点；
    // - 2~4+ 人沿宽幅柔和弧线前后错落排开，本机主控玩家优先居中/略靠前。
    if (allyCount == 1) {
        allyPos[0] = cocos2d::Vec2(0.0f, -1.42f);
    } else if (allyCount > 1) {
        int primaryIdx = 0;
        for (int i = 0; i < allyCount; ++i) {
            if (allies[static_cast<std::size_t>(i)].isPrimary) {
                primaryIdx = i;
                break;
            }
        }

        // 将主控玩家安排在视觉中心槽位，其余队友向两侧展开。
        std::vector<int> slotOrder;
        slotOrder.reserve(static_cast<std::size_t>(allyCount));
        for (int i = 0; i < allyCount; ++i) {
            if (i != primaryIdx) {
                slotOrder.push_back(i);
            }
        }
        const int centerSlot = allyCount / 2;
        slotOrder.insert(slotOrder.begin() + centerSlot, primaryIdx);

        const float spanX = std::min(7.4f, 2.4f + static_cast<float>(allyCount - 2) * 1.95f);
        for (int slot = 0; slot < allyCount; ++slot) {
            const int unitIdx = slotOrder[static_cast<std::size_t>(slot)];
            const float u = static_cast<float>(slot) / static_cast<float>(allyCount - 1);  // [0, 1]
            const float norm = u * 2.0f - 1.0f;                                            // [-1, 1]
            const float wx = norm * (spanX * 0.5f) + rng.nextSigned() * 0.08f;
            // 柔和弧线：中间略靠前（更近镜头），两侧略微后收并带前后错落感
            float wy = -1.52f + norm * norm * 0.44f + ((slot % 2 == 0) ? -0.07f : 0.10f);
            if (unitIdx == primaryIdx) {
                wy -= 0.10f;
            }
            allyPos[static_cast<std::size_t>(unitIdx)] =
                cocos2d::Vec2(clampf(wx, kSafeMinWx, kSafeMaxWx),
                              clampf(wy, kAllyMinWy, kAllyMaxWy));
        }
    }

    // 计算己方阵型重心作为敌方 120° 扇形排布圆心。
    cocos2d::Vec2 allyCentroid(0.0f, -1.42f);
    if (!allyPos.empty()) {
        cocos2d::Vec2 sum(0.0f, 0.0f);
        for (const auto& p : allyPos) {
            sum += p;
        }
        allyCentroid = sum / static_cast<float>(allyPos.size());
    }

    // 2. 敌方编队（围绕己方重心 120° 扇形紧密散布；>= 4 人时前弧/后弧品字形交错两层）。
    if (enemyCount == 1) {
        const float jitterDeg = rng.nextSigned() * 6.0f;
        const float theta = (90.0f + jitterDeg) * kDegToRad;
        const float radius = 2.42f + rng.nextSigned() * 0.10f;
        enemyPos[0] = cocos2d::Vec2(allyCentroid.x + std::cos(theta) * radius,
                                    allyCentroid.y + std::sin(theta) * radius);
    } else if (enemyCount > 1) {
        // 少人紧凑约 120° 内（2 人收紧在约 80° 形成近身压迫感，3 人约 116°），
        // 人数多或己方多人时平滑放宽至 132°~136° 充分利用宽屏舞台。
        float fanDeg = 120.0f;
        if (enemyCount == 2 && allyCount <= 2) {
            fanDeg = 78.0f;
        } else if (enemyCount == 3 && allyCount <= 2) {
            fanDeg = 116.0f;
        } else if (enemyCount >= 4 || allyCount >= 3) {
            fanDeg = std::min(136.0f, 124.0f + static_cast<float>(std::max(enemyCount - 3, allyCount - 2)) * 4.5f);
        }

        const float xStretch = (enemyCount >= 4 || allyCount >= 3) ? 1.24f : 1.08f;

        if (enemyCount < 4) {
            const float startDeg = 90.0f + fanDeg * 0.5f;  // 从左到右排布
            for (int i = 0; i < enemyCount; ++i) {
                const float u = static_cast<float>(i) / static_cast<float>(enemyCount - 1);
                const float deg = startDeg - u * fanDeg + rng.nextSigned() * 4.5f;
                const float rad = deg * kDegToRad;
                const float baseR = (enemyCount == 2 ? 2.48f : 2.68f) + rng.nextSigned() * 0.14f;
                enemyPos[static_cast<std::size_t>(i)] =
                    cocos2d::Vec2(allyCentroid.x + std::cos(rad) * baseR * xStretch,
                                  allyCentroid.y + std::sin(rad) * baseR);
            }
        } else {
            // 敌人 >= 4 名：自动拆分为“前弧 / 后弧”品字形交错双层。
            const int frontCount = enemyCount / 2;
            const int backCount = enemyCount - frontCount;
            const float frontSpanDeg = fanDeg * 0.72f;
            const float backSpanDeg = fanDeg;

            const float frontRadius = 2.38f;
            const float backRadius = 3.55f;

            int idx = 0;
            // 前弧（人数更少，角度夹在后弧间隙中，尽量减少对后排立牌遮挡）
            for (int i = 0; i < frontCount; ++i, ++idx) {
                const float u = frontCount > 1
                                    ? static_cast<float>(i) / static_cast<float>(frontCount - 1)
                                    : 0.5f;
                const float deg =
                    (90.0f + frontSpanDeg * 0.5f) - u * frontSpanDeg + rng.nextSigned() * 4.0f;
                const float rad = deg * kDegToRad;
                const float r = frontRadius + rng.nextSigned() * 0.12f;
                enemyPos[static_cast<std::size_t>(idx)] =
                    cocos2d::Vec2(allyCentroid.x + std::cos(rad) * r * xStretch,
                                  allyCentroid.y + std::sin(rad) * r);
            }
            // 后弧（略宽、纵深整体靠后并交错填满外扇区，避免外翼掉到前弧前方）
            for (int i = 0; i < backCount; ++i, ++idx) {
                const float u = backCount > 1
                                    ? static_cast<float>(i) / static_cast<float>(backCount - 1)
                                    : 0.5f;
                const float deg =
                    (90.0f + backSpanDeg * 0.5f) - u * backSpanDeg + rng.nextSigned() * 4.0f;
                const float rad = deg * kDegToRad;
                const float r = backRadius + rng.nextSigned() * 0.14f;
                enemyPos[static_cast<std::size_t>(idx)] =
                    cocos2d::Vec2(allyCentroid.x + std::cos(rad) * r * xStretch,
                                  allyCentroid.y + 0.82f + std::sin(rad) * (r * 0.78f));
            }
        }
    }

    // 3. 轻量排斥松弛迭代：同时约束同阵营最小间距与敌我跨阵营安全距离，避免重叠成团。
    const float minEnemyDist = 1.65f * crowd;
    const float minAllyDist = 1.55f * crowd;
    const float minCrossDist = 2.10f * crowd;

    auto repelPair = [](cocos2d::Vec2& a, cocos2d::Vec2& b, float minDist, float weightA,
                        float weightB) {
        // 将纵深按视觉压扁比加权，保证屏幕空间也不互相挤压
        const float dx = b.x - a.x;
        const float dy = (b.y - a.y) * 1.15f;
        const float distSq = dx * dx + dy * dy;
        if (distSq >= minDist * minDist) {
            return;
        }
        const float dist = std::sqrt(std::max(distSq, 0.0001f));
        const float push = (minDist - dist) * 0.52f;
        const float nx = distSq > 0.0001f ? (dx / dist) : 1.0f;
        const float ny = distSq > 0.0001f ? (dy / dist) : 0.0f;
        a.x -= nx * push * weightA;
        a.y -= (ny / 1.15f) * push * weightA;
        b.x += nx * push * weightB;
        b.y += (ny / 1.15f) * push * weightB;
    };

    for (int iter = 0; iter < 18; ++iter) {
        // 敌方两两排斥
        for (int i = 0; i < enemyCount; ++i) {
            for (int j = i + 1; j < enemyCount; ++j) {
                repelPair(enemyPos[static_cast<std::size_t>(i)],
                          enemyPos[static_cast<std::size_t>(j)], minEnemyDist, 0.5f, 0.5f);
            }
        }
        // 己方两两排斥
        for (int i = 0; i < allyCount; ++i) {
            for (int j = i + 1; j < allyCount; ++j) {
                repelPair(allyPos[static_cast<std::size_t>(i)],
                          allyPos[static_cast<std::size_t>(j)], minAllyDist, 0.5f, 0.5f);
            }
        }
        // 敌我跨阵营安全距离（优先推开敌方保持前线清晰）
        for (int i = 0; i < allyCount; ++i) {
            for (int j = 0; j < enemyCount; ++j) {
                repelPair(allyPos[static_cast<std::size_t>(i)],
                          enemyPos[static_cast<std::size_t>(j)], minCrossDist, 0.25f, 0.75f);
            }
        }
        // 约束在安全舞台边界内
        for (auto& p : allyPos) {
            p.x = clampf(p.x, kSafeMinWx, kSafeMaxWx);
            p.y = clampf(p.y, kAllyMinWy, kAllyMaxWy);
        }
        for (auto& p : enemyPos) {
            p.x = clampf(p.x, kSafeMinWx, kSafeMaxWx);
            p.y = clampf(p.y, kEnemyMinWy, kEnemyMaxWy);
        }
    }

    std::vector<BoardUnitPlacement> result;
    result.reserve(static_cast<std::size_t>(allyCount + enemyCount));

    for (int i = 0; i < allyCount; ++i) {
        const cocos2d::Vec2& wp = allyPos[static_cast<std::size_t>(i)];
        const float ds = depthScaleForWorldY(wp.y);
        result.push_back({allies[static_cast<std::size_t>(i)].id, true, wp, worldToScreen(wp), ds,
                          crowd, ds * crowd});
    }
    for (int i = 0; i < enemyCount; ++i) {
        const cocos2d::Vec2& wp = enemyPos[static_cast<std::size_t>(i)];
        const float ds = depthScaleForWorldY(wp.y);
        result.push_back({enemies[static_cast<std::size_t>(i)].id, false, wp, worldToScreen(wp), ds,
                          crowd, ds * crowd});
    }
    return result;
}

bool BattleBoardView::needsRebuild(const std::vector<AllyUnitData>& allies,
                                   const std::vector<EnemyUnitData>& enemies) const {
    if (allies.size() != lastAllyIds_.size() || enemies.size() != lastEnemyIds_.size()) {
        return true;
    }
    for (std::size_t i = 0; i < allies.size(); ++i) {
        if (allies[i].id != lastAllyIds_[i]) {
            return true;
        }
    }
    for (std::size_t i = 0; i < enemies.size(); ++i) {
        if (enemies[i].id != lastEnemyIds_[i]) {
            return true;
        }
    }
    return false;
}

void BattleBoardView::clearPieces() {
    for (auto* piece : allyPieces_) {
        if (piece != nullptr) {
            piece->detachHudFromParent();
        }
    }
    for (auto* piece : enemyPieces_) {
        if (piece != nullptr) {
            piece->detachHudFromParent();
        }
    }
    allyPieces_.clear();
    enemyPieces_.clear();
    piecesById_.clear();
    lastAllyIds_.clear();
    lastEnemyIds_.clear();
    hoveredUnitId_.clear();
    pressedEnemyId_.clear();

    if (pieceLayer_ != nullptr) {
        pieceLayer_->removeAllChildren();
    }
    if (hudLayer_ != nullptr) {
        hudLayer_->removeAllChildren();
    }
}

void BattleBoardView::syncUnits(const std::vector<AllyUnitData>& allies,
                                const std::vector<EnemyUnitData>& enemies,
                                std::uint32_t layoutSeed) {
    if (needsRebuild(allies, enemies)) {
        rebuildFormation(allies, enemies, layoutSeed);
        return;
    }

    for (std::size_t i = 0; i < allies.size() && i < allyPieces_.size(); ++i) {
        const auto& a = allies[i];
        UnitPieceVisualData data;
        data.id = a.id;
        data.name = a.name;
        data.isAlly = true;
        data.isPrimary = a.isPrimary;
        data.hp = a.hp;
        data.maxHp = a.maxHp;
        data.block = a.block;
        data.poison = a.poison;
        data.strength = a.strength;
        data.alive = a.alive;
        allyPieces_[i]->updateData(data, true);
    }

    for (std::size_t i = 0; i < enemies.size() && i < enemyPieces_.size(); ++i) {
        const auto& e = enemies[i];
        UnitPieceVisualData data;
        data.id = e.id;
        data.name = e.name;
        data.isAlly = false;
        data.isBoss = e.isBoss;
        data.hp = e.hp;
        data.maxHp = e.maxHp;
        data.block = e.block;
        data.poison = e.poison;
        data.strength = e.strength;
        data.alive = e.alive;
        data.intentText = e.intentText;
        data.intentKind = e.intentKind;
        enemyPieces_[i]->updateData(data, true);
        enemyPieces_[i]->setTargetable(targetingEnabled_ && e.alive);
    }
}

void BattleBoardView::rebuildFormation(const std::vector<AllyUnitData>& allies,
                                       const std::vector<EnemyUnitData>& enemies,
                                       std::uint32_t layoutSeed) {
    clearPieces();

    crowdScale_ = computeCrowdScale(static_cast<int>(allies.size()),
                                    static_cast<int>(enemies.size()));
    const float hudScale = clampf(0.84f + (crowdScale_ - 0.74f) * 0.62f, 0.82f, 1.0f);
    const auto placements = computeFormationLayout(allies, enemies, layoutSeed);

    auto& packs = ResourcePackManager::instance();
    const std::string allyBase = packs.resolvePieceBaseImage(true);
    const std::string enemyBase = packs.resolvePieceBaseImage(false);

    std::size_t placementIdx = 0;
    for (const auto& a : allies) {
        UnitPieceVisualData data;
        data.id = a.id;
        data.name = a.name;
        data.isAlly = true;
        data.isPrimary = a.isPrimary;
        data.hp = a.hp;
        data.maxHp = a.maxHp;
        data.block = a.block;
        data.poison = a.poison;
        data.strength = a.strength;
        data.alive = a.alive;
        data.baseImagePath = allyBase;
        data.standeeImagePath = packs.resolveCharacterImage(a.character);

        auto* piece = UnitPieceWidget::create(data);
        if (piece == nullptr) {
            ++placementIdx;
            continue;
        }
        const cocos2d::Vec2 wp =
            placementIdx < placements.size() ? placements[placementIdx].worldPos : cocos2d::Vec2(0, -1.4f);
        ++placementIdx;

        piece->setHomeWorldPos(wp);
        piece->setBaseHudScale(hudScale);
        piece->setMotionSyncCallback([this](UnitPieceWidget* moved) {
            syncPieceTransform(moved);
        });
        pieceLayer_->addChild(piece);
        if (cocos2d::Node* hud = piece->hudNode()) {
            hudLayer_->addChild(hud);
        }
        syncPieceTransform(piece);

        allyPieces_.push_back(piece);
        piecesById_[a.id] = piece;
        lastAllyIds_.push_back(a.id);
    }

    for (const auto& e : enemies) {
        UnitPieceVisualData data;
        data.id = e.id;
        data.name = e.name;
        data.isAlly = false;
        data.isBoss = e.isBoss;
        data.hp = e.hp;
        data.maxHp = e.maxHp;
        data.block = e.block;
        data.poison = e.poison;
        data.strength = e.strength;
        data.alive = e.alive;
        data.intentText = e.intentText;
        data.intentKind = e.intentKind;
        data.baseImagePath = enemyBase;
        data.standeeImagePath = e.resolvedImagePath.empty()
                                    ? packs.resolveEnemyImageById(e.templateId)
                                    : e.resolvedImagePath;

        auto* piece = UnitPieceWidget::create(data);
        if (piece == nullptr) {
            ++placementIdx;
            continue;
        }
        const cocos2d::Vec2 wp =
            placementIdx < placements.size() ? placements[placementIdx].worldPos : cocos2d::Vec2(0, 1.0f);
        ++placementIdx;

        piece->setHomeWorldPos(wp);
        piece->setBaseHudScale(hudScale);
        piece->setTargetable(targetingEnabled_ && e.alive);
        piece->setMotionSyncCallback([this](UnitPieceWidget* moved) {
            syncPieceTransform(moved);
        });
        pieceLayer_->addChild(piece);
        if (cocos2d::Node* hud = piece->hudNode()) {
            hudLayer_->addChild(hud);
        }
        syncPieceTransform(piece);

        enemyPieces_.push_back(piece);
        piecesById_[e.id] = piece;
        lastEnemyIds_.push_back(e.id);
    }

    syncAllHudPositions();
}

void BattleBoardView::syncPieceTransform(UnitPieceWidget* piece) {
    if (piece == nullptr) {
        return;
    }
    const cocos2d::Vec2 oldScreenPos = piece->getPosition();
    const cocos2d::Vec2& wp = piece->currentWorldPos();
    const cocos2d::Vec2 screenPos = worldToScreen(wp);
    const float finalScale = depthScaleForWorldY(wp.y) * crowdScale_;

    piece->setPosition(screenPos);
    piece->setScale(finalScale);
    // 按屏幕纵深 -screenY 排序：越靠前（screenY 越小）localZOrder 越大，实现前排遮挡后排的物理层次。
    piece->setLocalZOrder(-static_cast<int>(std::lround(screenPos.y * 10.0f)));

    // 运动中轻量平移对应 HUD（零堆分配、零每帧重算全表碰撞）
    if (cocos2d::Node* hud = piece->hudNode()) {
        if (hud->getParent() != nullptr && (oldScreenPos.x != 0.0f || oldScreenPos.y != 0.0f)) {
            const cocos2d::Vec2 delta = screenPos - oldScreenPos;
            const cocos2d::Size plate = piece->hudPlateSize();
            const float halfW = plate.width * 0.5f;
            const float halfH = plate.height * 0.5f;
            const cocos2d::Vec2 cur = hud->getPosition();
            hud->setPosition(cocos2d::Vec2(
                clampf(cur.x + delta.x, halfW + 10.0f, boardWidth_ - halfW - 10.0f),
                clampf(cur.y + delta.y, halfH + 4.0f, boardHeight_ - halfH - 4.0f)));
        }
    }
}

void BattleBoardView::syncAllHudPositions() {
    resolveSideHudOverlaps(enemyPieces_);
    resolveSideHudOverlaps(allyPieces_);
    updateHudZOrders();
}

void BattleBoardView::resolveSideHudOverlaps(const std::vector<UnitPieceWidget*>& pieces) {
    struct HudBox {
        UnitPieceWidget* piece = nullptr;
        cocos2d::Vec2 pos;
        float halfW = 78.0f;
        float halfH = 32.0f;
    };

    std::vector<HudBox> boxes;
    boxes.reserve(pieces.size());

    for (auto* piece : pieces) {
        if (piece == nullptr || piece->hudNode() == nullptr) {
            continue;
        }
        const cocos2d::Vec2 screenPos = piece->getPosition();
        const float pieceScale = piece->getScale();
        const cocos2d::Size plate = piece->hudPlateSize();
        const float halfW = plate.width * 0.5f;
        const float halfH = plate.height * 0.5f;

        // 敌方 HUD 统一挂在立牌头顶上方；己方 HUD 统一挂在底座前缘下方。
        float desiredY = screenPos.y;
        if (!piece->isAlly()) {
            desiredY = screenPos.y + (piece->standeeVisualHeight() + 14.0f) * pieceScale + halfH;
        } else {
            desiredY = screenPos.y - (piece->baseHalfHeight() + 10.0f) * pieceScale - halfH;
        }

        const float x = clampf(screenPos.x, halfW + 10.0f, boardWidth_ - halfW - 10.0f);
        const float y = clampf(desiredY, halfH + 4.0f, boardHeight_ - halfH - 4.0f);
        boxes.push_back({piece, cocos2d::Vec2(x, y), halfW, halfH});
    }

    // 对同侧相邻 HUD 框执行轻量碰撞微推避让，防止人多时血条/意图叠字。
    constexpr float kPadX = 6.0f;
    constexpr float kPadY = 4.0f;
    for (int iter = 0; iter < 12; ++iter) {
        for (std::size_t i = 0; i < boxes.size(); ++i) {
            for (std::size_t j = i + 1; j < boxes.size(); ++j) {
                auto& a = boxes[i];
                auto& b = boxes[j];
                const float overlapX = (a.halfW + b.halfW + kPadX) - std::fabs(b.pos.x - a.pos.x);
                const float overlapY = (a.halfH + b.halfH + kPadY) - std::fabs(b.pos.y - a.pos.y);
                if (overlapX <= 0.0f || overlapY <= 0.0f) {
                    continue;
                }

                // 优先沿重叠较小轴微推（横向空间充裕时优先左右推开，纵向仅温和分离）
                if (overlapX <= overlapY * 1.65f) {
                    const float dir = (b.pos.x >= a.pos.x) ? 1.0f : -1.0f;
                    const float shift = overlapX * 0.52f;
                    a.pos.x -= dir * shift;
                    b.pos.x += dir * shift;
                } else {
                    const float dir = (b.pos.y >= a.pos.y) ? 1.0f : -1.0f;
                    const float shift = overlapY * 0.52f;
                    a.pos.y -= dir * shift;
                    b.pos.y += dir * shift;
                }
            }
        }
        for (auto& box : boxes) {
            box.pos.x = clampf(box.pos.x, box.halfW + 10.0f, boardWidth_ - box.halfW - 10.0f);
            box.pos.y = clampf(box.pos.y, box.halfH + 4.0f, boardHeight_ - box.halfH - 4.0f);
        }
    }

    for (const auto& box : boxes) {
        box.piece->hudNode()->setPosition(box.pos);
    }
}

void BattleBoardView::updateHudZOrders() {
    auto applyZ = [this](UnitPieceWidget* piece) {
        if (piece == nullptr || piece->hudNode() == nullptr) {
            return;
        }
        const bool elevated = (piece->unitId() == hoveredUnitId_) ||
                              (piece->unitId() == pressedEnemyId_);
        if (elevated) {
            piece->hudNode()->setLocalZOrder(10000);
        } else {
            piece->hudNode()->setLocalZOrder(-static_cast<int>(std::lround(piece->getPositionY())));
        }
    };

    for (auto* p : allyPieces_) {
        applyZ(p);
    }
    for (auto* p : enemyPieces_) {
        applyZ(p);
    }
}

void BattleBoardView::setEnemyTargeting(bool enabled) {
    targetingEnabled_ = enabled;
    for (auto* enemy : enemyPieces_) {
        if (enemy != nullptr) {
            enemy->setTargetable(enabled && enemy->isAlive());
        }
    }
    if (!enabled && !pressedEnemyId_.empty()) {
        if (UnitPieceWidget* pressed = findUnit(pressedEnemyId_)) {
            pressed->setPressed(false);
        }
        pressedEnemyId_.clear();
    }
    updateHudZOrders();
}

void BattleBoardView::playUnitLunge(const std::string& attackerId, const std::string& targetId,
                                    float delay) {
    UnitPieceWidget* attacker = findUnit(attackerId);
    UnitPieceWidget* target = findUnit(targetId);
    if (attacker == nullptr) {
        return;
    }
    if (target != nullptr) {
        attacker->playLungeTo(target->homeWorldPos(), 0.34f, 0.58f, delay);
    } else {
        playUnitLungeToOpposite(attackerId, delay);
    }
}

void BattleBoardView::playUnitLungeToOpposite(const std::string& attackerId, float delay) {
    UnitPieceWidget* attacker = findUnit(attackerId);
    if (attacker == nullptr) {
        return;
    }
    const auto& oppositeList = attacker->isAlly() ? enemyPieces_ : allyPieces_;
    cocos2d::Vec2 sum(0.0f, 0.0f);
    int count = 0;
    for (auto* piece : oppositeList) {
        if (piece != nullptr && piece->isAlive()) {
            sum += piece->homeWorldPos();
            ++count;
        }
    }
    const cocos2d::Vec2 dest =
        count > 0 ? (sum / static_cast<float>(count))
                  : (attacker->homeWorldPos() +
                     cocos2d::Vec2(0.0f, attacker->isAlly() ? 1.8f : -1.8f));
    attacker->playLungeTo(dest, 0.32f, 0.42f, delay);
}

void BattleBoardView::playUnitSpin(const std::string& unitId, int halfTurns, float delay) {
    if (UnitPieceWidget* piece = findUnit(unitId)) {
        piece->playPaperSpin(halfTurns, 0.34f, delay);
    }
}

void BattleBoardView::playUnitHit(const std::string& unitId, const cocos2d::Color3B& flashColor,
                                  float delay) {
    if (UnitPieceWidget* piece = findUnit(unitId)) {
        piece->playHitShake(flashColor, 0.28f, 10.5f, delay);
    }
}

void BattleBoardView::playUnitBuff(const std::string& unitId, const cocos2d::Color3B& flashColor,
                                   float delay) {
    if (UnitPieceWidget* piece = findUnit(unitId)) {
        piece->playBuffFlash(flashColor, 0.28f, delay);
    }
}

cocos2d::Vec2 BattleBoardView::unitBoardPosition(const std::string& unitId) const {
    if (UnitPieceWidget* piece = findUnit(unitId)) {
        return piece->getPosition();
    }
    return cocos2d::Vec2(boardWidth_ * 0.5f, boardHeight_ * 0.5f);
}

UnitPieceWidget* BattleBoardView::findUnit(const std::string& unitId) const {
    const auto it = piecesById_.find(unitId);
    return it == piecesById_.end() ? nullptr : it->second;
}

UnitPieceWidget* BattleBoardView::hitTestEnemyFrontToBack(
    const cocos2d::Vec2& boardLocalPoint) const {
    UnitPieceWidget* best = nullptr;
    for (auto* enemy : enemyPieces_) {
        if (enemy == nullptr || !enemy->isAlive()) {
            continue;
        }
        if (best != nullptr && enemy->getLocalZOrder() <= best->getLocalZOrder()) {
            continue;
        }
        if (enemy->hitTestBoardPoint(boardLocalPoint)) {
            best = enemy;
        }
    }
    return best;
}

UnitPieceWidget* BattleBoardView::hitTestAnyUnitFrontToBack(
    const cocos2d::Vec2& boardLocalPoint) const {
    UnitPieceWidget* best = nullptr;
    auto checkList = [&best, &boardLocalPoint](const std::vector<UnitPieceWidget*>& list) {
        for (auto* piece : list) {
            if (piece == nullptr || !piece->isAlive()) {
                continue;
            }
            if (best != nullptr && piece->getLocalZOrder() <= best->getLocalZOrder()) {
                continue;
            }
            if (piece->hitTestBoardPoint(boardLocalPoint)) {
                best = piece;
            }
        }
    };
    checkList(enemyPieces_);
    checkList(allyPieces_);
    return best;
}

}  // namespace sbireui
