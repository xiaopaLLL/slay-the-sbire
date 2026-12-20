// =============================================================================
// 文件：Classes/run/BattleBuilder.cpp
// 职责：战斗组装函数实现。
// 说明：把 RunState 的角色/生命/牌组/遗物和 Encounter 的敌人数组组装成 BattleSetup。
// 调用关系：GameSession 调用 createBattle，先组装并校验，再交给新引擎开战。
// =============================================================================

#include "run/BattleBuilder.h"

#include <memory>
#include <string>
#include <utility>

#include "core/Card.h"
#include "data/CardLibrary.h"
#include "data/CharacterLibrary.h"
#include "data/EnemyLibrary.h"
#include "data/RelicLibrary.h"
#include "run/RunState.h"

namespace sbire {

namespace {
void loadPlayer(PlayerSetup& setup, const RunState& run, std::uint32_t seed) {
    setup.character = run.character();
    setup.playerName = characterDef(run.character()).name;
    setup.playerMaxHp = run.maxHp();
    setup.playerHp = run.hp();
    setup.seed = seed;

    // 整局按张保存 ID，重复 ID 也要逐张创建。战斗中洗牌、弃牌不改变整局牌组。
    for (const auto& id : run.deck()) {
        if (auto card = CardLibrary::create(id)) {
            setup.deck.push_back(std::move(card));
        }
    }

    // 保持获得顺序，供引擎依次分发回调。获得时增加的生命上限已经计入 run.maxHp()。
    for (const auto& id : run.relics()) {
        if (auto relic = createRelic(id)) {
            setup.relics.push_back(std::move(relic));
        }
    }
}

bool complete(const PlayerSetup& setup, const RunState& run) {
    return setup.deck.size() == run.deck().size() && setup.relics.size() == run.relics().size();
}
}  // namespace

BattleSetup makeBattleSetup(const RunState& run, const Encounter& encounter, std::uint32_t seed) {
    BattleSetup setup;
    loadPlayer(setup, run, seed);
    // 敌人只创建一份，编号来自遭遇中的位置。
    for (std::size_t i = 0; i < encounter.enemies.size(); ++i) {
        const auto& spawn = encounter.enemies[i];
        if (auto enemy = createEnemy(spawn.id, "enemy_" + std::to_string(i), spawn.hpBonus,
                                     spawn.strengthBonus)) {
            setup.enemies.push_back(std::move(enemy));
        }
    }
    return setup;
}

// 组装函数允许单独检查有效对象；正式开战必须完整创建遭遇、牌组和遗物。
// 使用新引擎启动，失败不会把上一场的 started() 误当成本次的结果。
std::unique_ptr<BattleEngine> createBattle(const RunState& run, const Encounter& encounter,
                                           std::uint32_t seed, const RunState* teammate) {
    auto setup = makeBattleSetup(run, encounter, seed);
    if (setup.enemies.empty() || setup.enemies.size() != encounter.enemies.size() ||
        !complete(setup, run)) {
        return nullptr;
    }

    if (teammate) {
        setup.playerName = "甲·" + setup.playerName;
        setup.teammate.emplace();
        loadPlayer(*setup.teammate, *teammate, seed ^ 0x9e3779b9u);
        if (!complete(*setup.teammate, *teammate)) return nullptr;
        setup.teammate->playerName = "乙·" + setup.teammate->playerName;
    }

    auto engine = std::make_unique<BattleEngine>();
    engine->start(std::move(setup));
    if (!engine->started()) {
        return nullptr;
    }
    return engine;
}

}  // namespace sbire
