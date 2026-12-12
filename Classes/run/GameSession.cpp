// =============================================================================
// 文件：Classes/run/GameSession.cpp
// 职责：图形界面跨场景单例实现。
// 说明：保存 RunState、RunMap、当前 Encounter 和 BattleEngine，并处理节点进入/奖励/营火。
// 调用关系：被所有 Scene 调用；是 GUI 侧流程状态的唯一入口。
// =============================================================================

#include "run/GameSession.h"

#include <algorithm>
#include <random>
#include <utility>

#include "core/BattleEngine.h"
#include "data/CardLibrary.h"
#include "data/RelicLibrary.h"
#include "run/BattleBuilder.h"

namespace sbire {

// 单例：GUI 所有场景共享同一份 RunState/RunMap/BattleEngine。
GameSession& GameSession::instance() {
    static GameSession session;
    return session;
}

GameSession::GameSession() {
    startNewRun(CharacterId::LanternKeeper);
}

GameSession::~GameSession() = default;

// 新开一局：重置随机种子、RunState、地图、战斗和首领标记。
void GameSession::startNewRun(CharacterId character, std::uint32_t seed) {
    const std::uint32_t actualSeed =
        seed != 0 ? seed : static_cast<std::uint32_t>(std::random_device{}());
    rng_ = Rng(actualSeed);
    run_.startNewRun(character);
    map_ = RunMap::generate(actualSeed);
    battle_.reset();
    encounter_ = Encounter{};
    bossDefeated_ = false;
}

// MapScene 负责界面可见性与切场景，RunMap 决定此刻能沿哪条边走。
bool GameSession::enterNode(int nodeId) {
    if (!map_.canEnter(nodeId)) {
        return false;
    }

    // 地图记录的是“已进入”。进入首领节点时战斗尚未开始，通关要看战斗结果。
    map_.enter(nodeId);
    battle_.reset();
    encounter_ = Encounter{};

    const NodeType type = map_.node(nodeId).type;
    if (type != NodeType::Battle && type != NodeType::Elite && type != NodeType::Boss) {
        return true;
    }

    // 整局随机数决定遭遇并给本场分配种子。之后洗牌、抽牌使用 BattleState 自己的 Rng。
    encounter_ = rollEncounter(type, rng_);
    BattleSetup setup = makeBattleSetup(run_, encounter_, rng_.nextInt(1, 1000000));
    battle_ = std::make_unique<BattleEngine>();
    // 这里依赖遭遇至少组装出一个敌人。空列表会让 start() 提前返回，无法读取 state()。
    battle_->start(std::move(setup));
    return true;
}

NodeType GameSession::currentNodeType() const {
    const int current = map_.currentNode();
    return current < 0 ? NodeType::Start : map_.node(current).type;
}

// 先让 RunState 统一写回生命和胜场。首领标记属于图形版会话，只有首领胜利才更新。
bool GameSession::settleBattle() {
    if (!battle_ || !battle_->started()) {
        return false;
    }
    const auto& state = battle_->state();
    if (!run_.settleBattle(map_.currentNode(), state)) {
        return false;
    }
    if (encounter_.boss && state.phase() == BattlePhase::Victory) {
        bossDefeated_ = true;
    }
    return true;
}

// 战后奖励：用 GameSession 的 Rng 从角色奖励池抽 count 张。
std::vector<std::string> GameSession::rollCardRewards(int count) {
    return CardLibrary::rewardChoices(rng_, run_.character(), count);
}

// 遗物奖励：过滤已拥有遗物后洗牌取前 count 件。
std::vector<std::string> GameSession::rollRelicRewards(int count) {
    std::vector<std::string> pool;
    for (const auto& id : allRelicIds()) {
        if (!run_.hasRelic(id)) {
            pool.push_back(id);
        }
    }
    std::shuffle(pool.begin(), pool.end(), rng_.engine());
    if (count >= 0 && count < static_cast<int>(pool.size())) {
        pool.resize(static_cast<std::size_t>(count));
    }
    return pool;
}

// 把选中的奖励卡写入 RunState 牌组。
bool GameSession::claimCard(const std::string& id) {
    return run_.addCard(id);
}

// 把选中的遗物写入 RunState，并应用获得时加成。
bool GameSession::claimRelic(const std::string& id) {
    return run_.addRelic(id);
}

// 界面显示本次实际能恢复的点数。
int GameSession::restHealAmount() const {
    return run_.restHealAmount();
}

// 执行营火恢复；RestScene 调用后回地图。
void GameSession::rest() {
    run_.heal(restHealAmount());
}

}  // namespace sbire
