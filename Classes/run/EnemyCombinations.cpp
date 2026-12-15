#include "run/EnemyCombinations.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <vector>

#include "core/Rng.h"

namespace sbire {

EnemyCombinations::EnemyCombinations()
    : normal_{
          {{"ash_wolf"}, DifficultyTag::Easy},
          {{"cinder_hound"}, DifficultyTag::Easy},
          {{"ash_moth"}, DifficultyTag::Easy},
          {{"corrupt_vine"}, DifficultyTag::Normal},
          {{"slag_sentinel"}, DifficultyTag::Normal},
          {{"cinder_hound", "ash_moth"}, DifficultyTag::Normal},
          {{"ash_wolf", "corrupt_vine"}, DifficultyTag::Hard},
          {{"slag_sentinel", "cinder_hound"}, DifficultyTag::Hard},
          {{"slag_sentinel", "ash_moth"}, DifficultyTag::Hard},
      },
      elite_{
          {{"ember_stoker"}, DifficultyTag::Elite},
          {{"chain_penitent"}, DifficultyTag::Elite},
          {{"mirror_wraith"}, DifficultyTag::Elite},
      },
      boss_{
          {{"ember_knight"}, DifficultyTag::Boss},
          {{"lamp_eater"}, DifficultyTag::Boss},
      } {}

int EnemyCombinations::targetTag(NodeType type, int row) {
    if (type == NodeType::Boss) {
        return static_cast<int>(DifficultyTag::Boss);
    }
    if (type == NodeType::Elite) {
        return static_cast<int>(DifficultyTag::Elite);
    }
    if (row <= 4) {
        return static_cast<int>(DifficultyTag::Easy);
    }
    if (row <= 9) {
        return static_cast<int>(DifficultyTag::Normal);
    }
    return static_cast<int>(DifficultyTag::Hard);
}

int EnemyCombinations::distance(DifficultyTag tag, int target) {
    const int delta = static_cast<int>(tag) - target;
    return delta < 0 ? -delta : delta;
}

const EnemyCombination* EnemyCombinations::selectRandom(Rng& rng, NodeType type, int row) const {
    const std::vector<EnemyCombination>* pool = nullptr;
    if (type == NodeType::Battle) {
        pool = &normal_;
    } else if (type == NodeType::Elite) {
        pool = &elite_;
    } else if (type == NodeType::Boss) {
        pool = &boss_;
    }

    if (pool == nullptr || pool->empty()) {
        return nullptr;
    }

    const int target = targetTag(type, row);
    const int upper = target >= static_cast<int>(DifficultyTag::Elite) ? target : target + 1;

    std::vector<const EnemyCombination*> candidates;
    std::vector<int> weights;
    for (const auto& combination : *pool) {
        const int tag = static_cast<int>(combination.tag);
        if (tag < target || tag > upper) {
            continue;
        }
        candidates.push_back(&combination);
        // 越靠近目标层权重越高：目标 2，下一档 1。
        weights.push_back(2 - (tag - target));
    }

    // 候选为空时退化为“距离目标最近的组合”，避免直接返回空遭遇。
    if (candidates.empty()) {
        int bestDistance = std::numeric_limits<int>::max();
        for (const auto& combination : *pool) {
            bestDistance = std::min(bestDistance, distance(combination.tag, target));
        }
        for (const auto& combination : *pool) {
            if (distance(combination.tag, target) == bestDistance) {
                candidates.push_back(&combination);
            }
        }
    }

    if (candidates.empty() ||
        candidates.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        return nullptr;
    }

    int totalWeight = 0;
    for (int weight : weights) {
        totalWeight += weight;
    }
    if (totalWeight <= 0) {
        const int index = rng.nextInt(0, static_cast<int>(candidates.size()) - 1);
        return index >= 0 && static_cast<std::size_t>(index) < candidates.size()
                   ? candidates[static_cast<std::size_t>(index)]
                   : nullptr;
    }

    int roll = rng.nextInt(0, totalWeight - 1);
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        roll -= weights[i];
        if (roll < 0) {
            return candidates[i];
        }
    }
    return candidates.back();
}

}  // namespace sbire
