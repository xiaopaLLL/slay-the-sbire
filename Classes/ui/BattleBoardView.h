#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "cocos2d.h"
#include "core/BattleTypes.h"

namespace sbireui {

class UnitPieceWidget;

// 己方单位数据（当前单人传入 1 名，预留 2~4 人多玩家编队扩展）。
struct AllyUnitData {
    std::string id;
    std::string name;
    sbire::CharacterId character = sbire::CharacterId::LanternKeeper;
    bool isPrimary = false;
    int hp = 1;
    int maxHp = 1;
    int block = 0;
    int poison = 0;
    int strength = 0;
    bool alive = true;
};

// 敌方单位数据。
struct EnemyUnitData {
    std::string id;
    std::string templateId;
    std::string name;
    int hp = 1;
    int maxHp = 1;
    int block = 0;
    int poison = 0;
    int strength = 0;
    bool alive = true;
    std::string intentText;
    sbire::IntentKind intentKind = sbire::IntentKind::Unknown;
    bool isBoss = false;
    std::string resolvedImagePath;
};

// 棋子站位计算结果（便于布局调试与多人数阵型验证）。
struct BoardUnitPlacement {
    std::string id;
    bool isAlly = false;
    cocos2d::Vec2 worldPos;
    cocos2d::Vec2 screenPos;
    float depthScale = 1.0f;
    float crowdScale = 1.0f;
    float finalScale = 1.0f;
};

// 类战棋 2.5D 纸片立牌战斗舞台：
// - 三层分离渲染：floorLayer_(z=0) -> pieceLayer_(z=10, 按 -screenY 排序) -> hudLayer_(z=20)；
// - 60°/120° 平行四边形斜俯视棋盘 + 连续地面坐标线性仿射投影（无梯形透视畸变）；
// - 支持 1~4+ 己方与多敌方紧凑 120° 扇形散布、双弧交错、排斥松弛、防拥挤缩放与 HUD 碰撞避让。
class BattleBoardView : public cocos2d::Node {
public:
    using EnemyClickCallback = std::function<void(const std::string&)>;

    static BattleBoardView* create(float width, float height);
    ~BattleBoardView() override;

    void setEnemyClickCallback(EnemyClickCallback callback) {
        onEnemyClick_ = std::move(callback);
    }

    // 同步场上己方/敌方单位；若阵容变更则重建棋子与阵型，否则原地刷新数值与状态动效。
    void syncUnits(const std::vector<AllyUnitData>& allies,
                   const std::vector<EnemyUnitData>& enemies, std::uint32_t layoutSeed = 1337u);

    // 选中单体敌人牌时点亮存活敌方棋子底座光环并开启前排优先点选。
    void setEnemyTargeting(bool enabled);

    // 连续世界坐标 <-> 棋盘局部屏幕坐标（线性仿射投影，无梯形畸变）。
    cocos2d::Vec2 worldToScreen(const cocos2d::Vec2& worldPos) const;
    float depthScaleForWorldY(float wy) const;
    static float computeCrowdScale(int allyCount, int enemyCount);

    // 暴露纯阵型布局计算接口，便于验证 1v2 / 1v3 / 4v5 等编队参数。
    std::vector<BoardUnitPlacement> computeFormationLayout(
        const std::vector<AllyUnitData>& allies, const std::vector<EnemyUnitData>& enemies,
        std::uint32_t layoutSeed) const;

    // 棋子动效触发接口（由 BattleScene 在出牌结算与敌方回合调用）。
    void playUnitLunge(const std::string& attackerId, const std::string& targetId,
                       float delay = 0.0f);
    void playUnitLungeToOpposite(const std::string& attackerId, float delay = 0.0f);
    void playUnitSpin(const std::string& unitId, int halfTurns = 2, float delay = 0.0f);
    void playUnitHit(const std::string& unitId,
                     const cocos2d::Color3B& flashColor = cocos2d::Color3B(255, 108, 96),
                     float delay = 0.0f);
    void playUnitBuff(const std::string& unitId, const cocos2d::Color3B& flashColor,
                      float delay = 0.0f);

    // 返回单位当前屏幕坐标（棋盘局部坐标）；找不到时返回舞台中心。
    cocos2d::Vec2 unitBoardPosition(const std::string& unitId) const;

private:
    bool initWithSize(float width, float height);
    void drawParallelogramBoard();
    void registerInputListeners();

    bool needsRebuild(const std::vector<AllyUnitData>& allies,
                      const std::vector<EnemyUnitData>& enemies) const;
    void clearPieces();
    void rebuildFormation(const std::vector<AllyUnitData>& allies,
                          const std::vector<EnemyUnitData>& enemies, std::uint32_t layoutSeed);

    void syncPieceTransform(UnitPieceWidget* piece);
    void syncAllHudPositions();
    void resolveSideHudOverlaps(const std::vector<UnitPieceWidget*>& pieces);
    void updateHudZOrders();

    UnitPieceWidget* findUnit(const std::string& unitId) const;
    UnitPieceWidget* hitTestEnemyFrontToBack(const cocos2d::Vec2& boardLocalPoint) const;
    UnitPieceWidget* hitTestAnyUnitFrontToBack(const cocos2d::Vec2& boardLocalPoint) const;

    float boardWidth_ = 1280.0f;
    float boardHeight_ = 432.0f;
    float worldOriginX_ = 640.0f;
    float worldOriginY_ = 178.0f;
    float crowdScale_ = 1.0f;

    cocos2d::Node* floorLayer_ = nullptr;
    cocos2d::Node* pieceLayer_ = nullptr;
    cocos2d::Node* hudLayer_ = nullptr;

    std::vector<UnitPieceWidget*> allyPieces_;
    std::vector<UnitPieceWidget*> enemyPieces_;
    std::unordered_map<std::string, UnitPieceWidget*> piecesById_;
    std::vector<std::string> lastAllyIds_;
    std::vector<std::string> lastEnemyIds_;

    bool targetingEnabled_ = false;
    std::string hoveredUnitId_;
    std::string pressedEnemyId_;
    EnemyClickCallback onEnemyClick_;
};

}  // namespace sbireui
