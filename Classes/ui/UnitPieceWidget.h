#pragma once

#include <functional>
#include <string>

#include "cocos2d.h"
#include "core/BattleTypes.h"

namespace sbireui {

class Bar;

// 棋子展示所需的数据快照（不耦合 BattleState，便于复用与多玩家扩展）。
struct UnitPieceVisualData {
    std::string id;
    std::string name;
    bool isAlly = false;
    bool isPrimary = false;
    bool isBoss = false;
    int hp = 1;
    int maxHp = 1;
    int block = 0;
    int poison = 0;
    int strength = 0;
    bool alive = true;
    std::string intentText;
    sbire::IntentKind intentKind = sbire::IntentKind::Unknown;
    std::string baseImagePath;
    std::string standeeImagePath;
};

// 2.5D 纸片立牌棋子组件：
// - 本体挂载在 BattleBoardView::pieceLayer_，由「底座 + 2D 纸片立牌 + 目标光环」构成；
// - HUD 面板（名称/血条/状态/意图）作为独立节点 hudNode()，由 BattleBoardView 挂载在 hudLayer_，
//   确保前排立牌永不遮挡后排血条与意图；
// - 支持可组合的纸片风动效（绕竖直中轴自转、地面前冲平移、受击高频抖动与闪色、阵亡倾倒灰化）。
class UnitPieceWidget : public cocos2d::Node {
public:
    using MotionSyncCallback = std::function<void(UnitPieceWidget*)>;

    static UnitPieceWidget* create(const UnitPieceVisualData& data);
    ~UnitPieceWidget() override;

    void update(float dt) override;

    void updateData(const UnitPieceVisualData& data, bool animateStateChanges = true);

    const std::string& unitId() const {
        return data_.id;
    }
    bool isAlly() const {
        return data_.isAlly;
    }
    bool isAlive() const {
        return data_.alive;
    }
    bool isTargetable() const {
        return targetable_ && data_.alive;
    }

    // 供 BattleBoardView 挂载到 hudLayer_ 的独立 HUD 节点。
    cocos2d::Node* hudNode() const {
        return hudRoot_;
    }
    void detachHudFromParent();
    cocos2d::Size hudPlateSize() const;
    float standeeVisualHeight() const {
        return standeeHeight_;
    }
    float baseHalfHeight() const {
        return baseHalfHeight_;
    }

    // 世界坐标与缩放同步接口（由 BattleBoardView 在布局与每帧前冲时调用）。
    void setHomeWorldPos(const cocos2d::Vec2& worldPos);
    const cocos2d::Vec2& homeWorldPos() const {
        return homeWorldPos_;
    }
    const cocos2d::Vec2& currentWorldPos() const {
        return currentWorldPos_;
    }
    void setBaseHudScale(float scale);
    void setMotionSyncCallback(MotionSyncCallback cb) {
        motionSyncCallback_ = std::move(cb);
    }

    // 目标高亮与悬停反馈。
    void setTargetable(bool targetable);
    void setHovered(bool hovered);
    void setPressed(bool pressed);

    // 命中检测（输入为 BattleBoardView 局部坐标，同时覆盖底座椭圆与立牌矩形）。
    bool hitTestBoardPoint(const cocos2d::Vec2& boardLocalPoint) const;

    // 纸片风可组合动效（所有时长自动乘以 GameSettings::battleAnimationScale()）。
    void playPaperSpin(int halfTurns = 2, float baseDuration = 0.34f, float delay = 0.0f);
    void playLungeTo(const cocos2d::Vec2& targetWorldPos, float baseDuration = 0.34f,
                     float approachRatio = 0.60f, float delay = 0.0f);
    void playHitShake(const cocos2d::Color3B& flashColor = cocos2d::Color3B(255, 108, 96),
                      float baseDuration = 0.28f, float intensity = 10.5f, float delay = 0.0f);
    void playBuffFlash(const cocos2d::Color3B& flashColor, float baseDuration = 0.26f,
                       float delay = 0.0f);
    void playDeathAnimation(float baseDuration = 0.36f);
    void setDeadImmediate();

private:
    struct SpinAnim {
        bool active = false;
        float delay = 0.0f;
        float elapsed = 0.0f;
        float duration = 0.34f;
        int halfTurns = 2;
    };

    struct LungeAnim {
        bool active = false;
        float delay = 0.0f;
        float elapsed = 0.0f;
        float duration = 0.34f;
        cocos2d::Vec2 startWorld;
        cocos2d::Vec2 peakWorld;
    };

    struct ShakeAnim {
        bool active = false;
        float delay = 0.0f;
        float elapsed = 0.0f;
        float duration = 0.28f;
        float intensity = 10.0f;
    };

    struct FlashAnim {
        bool active = false;
        float delay = 0.0f;
        float elapsed = 0.0f;
        float duration = 0.24f;
        cocos2d::Color3B color = cocos2d::Color3B::WHITE;
    };

    struct DeathAnim {
        bool active = false;
        float elapsed = 0.0f;
        float duration = 0.36f;
        float targetAngle = 82.0f;
    };

    bool initWith(const UnitPieceVisualData& data);
    void buildShadowAndTargetRing();
    void buildBaseVisual();
    void buildStandeeVisual();
    void buildHudNode();
    void refreshHudVisual();
    void refreshHighlightVisual();
    void applyStandeeColor(const cocos2d::Color3B& color);
    void drawTargetRing(const cocos2d::Color4F& color, float lineWidth);

    UnitPieceVisualData data_;

    cocos2d::DrawNode* shadowNode_ = nullptr;
    cocos2d::DrawNode* targetRing_ = nullptr;
    cocos2d::Node* baseContainer_ = nullptr;
    cocos2d::Node* standeePivot_ = nullptr;
    cocos2d::Sprite* standeeSprite_ = nullptr;
    cocos2d::Node* standeePlaceholder_ = nullptr;

    // 独立挂载在 BattleBoardView::hudLayer_ 上的 HUD 节点（由本对象 retain 管理生命周期）。
    cocos2d::Node* hudRoot_ = nullptr;
    cocos2d::LayerColor* hudBorder_ = nullptr;
    cocos2d::LayerColor* hudBg_ = nullptr;
    cocos2d::LayerColor* hudAccentStrip_ = nullptr;
    cocos2d::Label* hudIntentLabel_ = nullptr;
    cocos2d::Label* hudNameLabel_ = nullptr;
    cocos2d::Label* hudHpLabel_ = nullptr;
    cocos2d::Label* hudStatusLabel_ = nullptr;
    Bar* hudHpBar_ = nullptr;

    float baseHalfWidth_ = 52.0f;
    float baseHalfHeight_ = 30.0f;
    float standeeWidth_ = 88.0f;
    float standeeHeight_ = 132.0f;
    float hudWidth_ = 156.0f;
    float hudHeight_ = 64.0f;
    float hudScale_ = 1.0f;

    cocos2d::Vec2 homeWorldPos_;
    cocos2d::Vec2 currentWorldPos_;
    MotionSyncCallback motionSyncCallback_;

    bool targetable_ = false;
    bool hovered_ = false;
    bool pressed_ = false;
    bool wasAlive_ = true;
    int lastRingStyle_ = -1;
    bool hasAppliedTint_ = false;
    cocos2d::Color3B lastAppliedTint_ = cocos2d::Color3B::WHITE;
    float ringPulsePhase_ = 0.0f;
    float idleBreathPhase_ = 0.0f;

    SpinAnim spinAnim_;
    LungeAnim lungeAnim_;
    ShakeAnim shakeAnim_;
    FlashAnim flashAnim_;
    DeathAnim deathAnim_;
};

}  // namespace sbireui
