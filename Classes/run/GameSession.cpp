// 图形版与控制台共享的整局流程。界面只提交选择、读取阶段，无需自行抽奖或写回战果。
#include "run/GameSession.h"

#include <algorithm>
#include <random>
#include <utility>

#include "core/BattleEngine.h"
#include "data/CardLibrary.h"
#include "data/RelicLibrary.h"
#include "run/BattleBuilder.h"

namespace sbire {

// 只有图形版走这个入口，控制台的会话随 ActRunner 一起创建和销毁。
GameSession& GameSession::instance() {
    static GameSession session(CharacterId::LanternKeeper, std::random_device{}());
    return session;
}

// 构造时精确使用传入的种子，保证控制台 --seed 0 也可复现。
GameSession::GameSession(CharacterId character, std::uint32_t seed, RelicOffer offer)
    : map_(RunMap::generate(seed)), rng_(seed), offer_(offer) {
    run_.startNewRun(character);
}

GameSession::~GameSession() = default;

// 重开保留入口的遗物选法，其他进度全部重置。地图和流程使用独立的随机数引擎。所有的全局状态都在这里初始化，避免图形版的场景误读旧的遭遇和引擎。
void GameSession::startNewRun(CharacterId character, std::uint32_t seed) {
    const auto actualSeed = seed != 0 ? seed : static_cast<std::uint32_t>(std::random_device{}());//全盘种子用来复现
    rng_ = Rng(actualSeed);
    run_.startNewRun(character);//初始牌组，遗物创建全在这里
    map_ = RunMap::generate(actualSeed);
    battle_.reset();
    encounter_ = Encounter{};
    cardRewards_.clear();
    relicRewards_.clear();
    phase_ = RunPhase::Map;
}

// 先准备新房间，再标记访问。走不到、当前房间未结束或开战失败都不能跳到下一站。
bool GameSession::enterNode(int nodeId) {
    if (phase_ != RunPhase::Map || !map_.canEnter(nodeId)) {
        return false;
    }

    const NodeType type = map_.node(nodeId).type;
    RunPhase next = RunPhase::Map;
    Encounter encounter;
    std::unique_ptr<BattleEngine> battle;
    switch (type) {
        case NodeType::Start:
            break;
        case NodeType::Rest:
            next = RunPhase::Rest;
            break;
        case NodeType::Treasure:
            prepareRelics();
            next = RunPhase::Treasure;
            break;
        case NodeType::Battle:
        case NodeType::Elite:
        case NodeType::Boss: {
            // 在随机数副本上生成遭遇。只有成功创建整场战斗，才消耗本局随机数。
            Rng trial = rng_;
            encounter = rollEncounter(type, map_.node(nodeId).row, trial);
            battle = createBattle(run_, encounter, trial.nextInt(1, 1000000));
            if (!battle) {
                return false;
            }
            rng_ = std::move(trial);
            next = RunPhase::Battle;
            break;
        }
    }

    // 非战斗房间也会在这里清理上一次战斗，避免场景误读旧的遭遇和引擎。
    map_.enter(nodeId);
    encounter_ = std::move(encounter);
    battle_ = std::move(battle);
    phase_ = next;
    return true;
}

// 未走进起点时，沿用原有的起点类型。
NodeType GameSession::currentNodeType() const {
    const int current = map_.currentNode();
    return current < 0 ? NodeType::Start : map_.node(current).type;
}

// 指针存在且引擎已启动，调用方才能读取 state()。
bool GameSession::hasBattle() const {
    return battle_ && battle_->started();
}

// 只有首次写回成功才转阶段。败北和首领胜利都不抽奖，重复请求也不消耗随机数。
bool GameSession::settleBattle() {
    if (phase_ != RunPhase::Battle || !hasBattle()) {
        return false;
    }
    const auto& state = battle_->state();
    if (!run_.settleBattle(map_.currentNode(), state)) {
        return false;
    }

    if (state.phase() == BattlePhase::Defeat) {//把run_的phase_传回session的phase_，让session知道战斗已经结束
        phase_ = RunPhase::Defeat;
    } else if (encounter_.boss) {
        phase_ = RunPhase::Victory;
    } else {
        // 选牌之前就固定精英遗物。重建界面、改选或跳过都不会改变这批候选。
        cardRewards_ = CardLibrary::rewardChoices(rng_, run_.character(), 3);
        if (encounter_.elite) {
            prepareRelics();
        }
        phase_ = RunPhase::Reward;
    }
    return true;
}

// 精英和宝箱共用未持有遗物池。先洗牌再截断，遴选数量不改变随机数消耗顺序。
void GameSession::prepareRelics() {
    relicRewards_.clear();
    for (const auto& id : allRelicIds()) {
        if (!run_.hasRelic(id)) {
            relicRewards_.push_back(id);
        }
    }
    std::shuffle(relicRewards_.begin(), relicRewards_.end(), rng_.engine());
    const std::size_t limit = offer_ == RelicOffer::Single ? 1 : 2;
    if (relicRewards_.size() > limit) {
        relicRewards_.resize(limit);
    }
}

// 选卡成功和跳过都会消耗本次选卡机会，精英有遗物时必须先处理它。
void GameSession::finishCardReward() {
    cardRewards_.clear();
    phase_ = relicRewards_.empty() ? RunPhase::Map : RunPhase::RelicReward;
}

// 本局可以有同名牌，但每次只能从当前候选中选一次。失败时保留候选以便重试。
bool GameSession::claimCard(const std::string& id) {
    if (phase_ != RunPhase::Reward ||
        std::find(cardRewards_.begin(), cardRewards_.end(), id) == cardRewards_.end() ||
        !run_.addCard(id)) {
        return false;
    }
    finishCardReward();
    return true;
}

// 奖池为空时也能显式跳过，继续处理精英遗物或返回地图。
bool GameSession::skipCardReward() {
    if (phase_ != RunPhase::Reward) {
        return false;
    }
    finishCardReward();
    return true;
}

// 选牌前不能提前取走精英遗物。成功领取后清空整批候选，禁止再选另一件。
bool GameSession::claimRelic(const std::string& id) {
    if ((phase_ != RunPhase::RelicReward && phase_ != RunPhase::Treasure) ||
        std::find(relicRewards_.begin(), relicRewards_.end(), id) == relicRewards_.end() ||
        !run_.addRelic(id)) {
        return false;
    }
    relicRewards_.clear();
    phase_ = RunPhase::Map;
    return true;
}

// 预览与执行共用实际可恢复量。满血也能完成休息，但同一节点不能再次治疗。
int GameSession::restHealAmount() const {
    return phase_ == RunPhase::Rest ? run_.restHealAmount() : 0;
}

bool GameSession::rest() {
    if (phase_ != RunPhase::Rest) {
        return false;
    }
    run_.heal(restHealAmount());
    phase_ = RunPhase::Map;
    return true;
}

// 主动离开不会治疗，也不会把未拾取的宝箱内容带到下一站。
bool GameSession::leaveRoom() {
    if (phase_ != RunPhase::Rest && phase_ != RunPhase::Treasure) {
        return false;
    }
    relicRewards_.clear();
    phase_ = RunPhase::Map;
    return true;
}

}  // namespace sbire
