// =============================================================================
// 文件：Classes/run/BattleBuilder.cpp
// 职责：战斗组装函数实现。
// 说明：把 RunState 的角色/生命/牌组/遗物和 Encounter 的敌人数组组装成 BattleSetup。
// 调用关系：被 ActRunner 和 GameSession 调用，结果交给 BattleEngine::start。
// =============================================================================

#include "run/BattleBuilder.h"

#include <memory>
#include <string>

#include "core/Card.h"
#include "data/CardLibrary.h"
#include "data/CharacterLibrary.h"
#include "data/EnemyLibrary.h"
#include "data/RelicLibrary.h"
#include "run/RunState.h"

namespace sbire {

// 纯组装函数：RunState（角色/生命/牌组/遗物）+ Encounter（敌人数组）→ BattleSetup。
// 不修改 RunState；调用方把结果交给 BattleEngine::start。
BattleSetup makeBattleSetup(const RunState& run, const Encounter& encounter, std::uint32_t seed) {
    BattleSetup setup;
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

    // 同种敌人也能靠原始位置区分。未知模板会被跳过，因此实例 ID 的数字可能不连续。
    for (std::size_t i = 0; i < encounter.enemies.size(); ++i) {
        const EnemySpawn& spawn = encounter.enemies[i];
        if (auto enemy = createEnemy(spawn.id, "enemy_" + std::to_string(i), spawn.hpBonus,
                                     spawn.strengthBonus)) {
            setup.enemies.push_back(std::move(enemy));
        }
    }

    // 保持获得顺序，供引擎依次分发回调。获得时增加的生命上限已经计入 run.maxHp()。
    for (const auto& id : run.relics()) {
        if (auto relic = createRelic(id)) {
            setup.relics.push_back(std::move(relic));
        }
    }

    return setup;
}

}  // namespace sbire
