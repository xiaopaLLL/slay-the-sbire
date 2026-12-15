#include "run/EnemyCombinations.h"

#include <limits>

#include "core/Rng.h"

namespace sbire {

EnemyCombinations::EnemyCombinations()
    : totalEnemyCombinations_{{"ash_wolf"},
                              {"corrupt_vine"},
                              {"ash_wolf", "corrupt_vine"}} {}

const EnemyCombinations::Combination* EnemyCombinations::selectRandom(Rng& rng) const {
    if (totalEnemyCombinations_.empty() ||
        totalEnemyCombinations_.size() >
            static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        return nullptr;
    }

    const int index = rng.nextInt(0, static_cast<int>(totalEnemyCombinations_.size()) - 1);
    if (index < 0 || static_cast<std::size_t>(index) >= totalEnemyCombinations_.size()) {
        return nullptr;
    }
    return &totalEnemyCombinations_[static_cast<std::size_t>(index)];
}

}  // namespace sbire
