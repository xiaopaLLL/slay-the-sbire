#pragma once

#include <string>
#include <vector>

namespace sbire {

class Rng;

class EnemyCombinations {
public:
    using Combination = std::vector<std::string>;

    EnemyCombinations();

    const Combination* selectRandom(Rng& rng) const;

private:
    std::vector<Combination> totalEnemyCombinations_;
};

}  // namespace sbire
