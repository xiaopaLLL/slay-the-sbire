// =============================================================================
// 文件：Classes/run/Encounter.cpp
// 职责：遭遇生成实现。
// 说明：按节点类型生成普通/精英/首领敌人数组，并设置显示名。
// 调用关系：GameSession 生成本场遭遇，再交给 BattleBuilder 校验和开战。
// =============================================================================

#include "run/Encounter.h"

#include <algorithm>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "core/Rng.h"
#include "data/EnemyLibrary.h"

namespace sbire {
namespace {

class EnemyCombinations {
public:
    using Combination = std::vector<std::string>;

    explicit EnemyCombinations(const std::vector<std::string>& validEnemyIds)
        : validEnemyIds_(validEnemyIds) {}

    bool addCombination(Combination combination) {
        if (combination.empty()) {
            return false;
        }

        for (const auto& enemyId : combination) {
            if (std::find(validEnemyIds_.begin(), validEnemyIds_.end(), enemyId) ==
                validEnemyIds_.end()) {
                return false;
            }
        }

        auto& candidates =
            combination.size() == 1 ? singleEnemyCombinations_ : multiEnemyCombinations_;
        candidates.push_back(std::move(combination));
        return true;
    }

    const Combination* selectRandom(Rng& rng) const {
        if (singleEnemyCombinations_.empty() || multiEnemyCombinations_.empty()) {
            return nullptr;
        }

        const bool selectSingleEnemy = rng.nextInt(0, 1) == 0;
        const auto& candidates =
            selectSingleEnemy ? singleEnemyCombinations_ : multiEnemyCombinations_;
        if (candidates.size() >
            static_cast<std::size_t>(std::numeric_limits<int>::max())) {
            return nullptr;
        }

        const int index = rng.nextInt(0, static_cast<int>(candidates.size()) - 1);
        if (index < 0 || static_cast<std::size_t>(index) >= candidates.size()) {
            return nullptr;
        }
        return &candidates[static_cast<std::size_t>(index)];
    }

private:
    std::vector<std::string> validEnemyIds_;
    std::vector<Combination> singleEnemyCombinations_;
    std::vector<Combination> multiEnemyCombinations_;
};

}  // namespace

// 按节点类型生成遭遇：首领单独出场，普通和精英战从单/多敌人固定组合中抽取。
// 精英只给少量生命加成，避免双敌人难度过高。
//目前调用EnemyCombinations的selectRandom传入，具体的随即组后在EnemyCombinations中通过singleEnemyCombinations_和multiEnemyCombinations_维护，
//通过addCombination添加
Encounter rollEncounter(NodeType type, Rng& rng) {
    Encounter encounter;

    if (type == NodeType::Boss) {
        encounter.enemies.push_back({"ember_knight", 0, 0});
        encounter.name = enemyName("ember_knight");
        encounter.boss = true;
        return encounter;
    }

    // 非战斗节点不生成敌人。空遭遇由 createBattle 拒绝，不消耗无效的随机下标。
    if (type != NodeType::Battle && type != NodeType::Elite) {
        return encounter;
    }

    // 单敌人各自作为固定候选；多敌人候选按敌人族显式组合，不由列表顺序推导。
    // 单/多敌人先等概率抽取一类，再从该类的固定组合中抽取。
    const auto normals = normalEnemyIds();
    if (normals.empty()) {
        return encounter;
    }

    EnemyCombinations enemyCombinations(normals);
    for (const auto& enemyId : normals) {
        if (!enemyCombinations.addCombination({enemyId})) {
            return encounter;
        }
    }
    if (!enemyCombinations.addCombination({"ash_wolf", "corrupt_vine"})) {
        return encounter;
    }
    const auto* selectedEnemies = enemyCombinations.selectRandom(rng);// 可能返回 nullptr，表示没有可用组合。
    if (selectedEnemies == nullptr) {
        return encounter;
    }

    const int hpBonus = type == NodeType::Elite ? 4 : -8;
    const int strengthBonus = 0;

    for (const auto& enemyId : *selectedEnemies) {
        encounter.enemies.push_back({enemyId, hpBonus, strengthBonus});
        if (!encounter.name.empty()) {
            encounter.name += " + ";
        }
        encounter.name += enemyName(enemyId);
    }

    if (type == NodeType::Elite) {
        encounter.name = "精英·" + encounter.name;
        encounter.elite = true;
    }
    return encounter;
}

}  // namespace sbire
