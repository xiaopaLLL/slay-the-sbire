#pragma once

#include <string>
#include <vector>

#include "run/RunMap.h"

namespace sbire {

class Rng;

// 难度标签：层数只决定目标难度带，随机只在带内发生。
enum class DifficultyTag {
    Easy = 1,
    Normal = 2,
    Hard = 3,
    Elite = 4,
    Boss = 5,
};

struct EnemyCombination {
    std::vector<std::string> ids;
    DifficultyTag tag = DifficultyTag::Normal;
};

class EnemyCombinations {
public:
    EnemyCombinations();

    // 按节点类型和层数选择组合；返回的指针由本对象持有。
    const EnemyCombination* selectRandom(Rng& rng, NodeType type, int row) const;

private:
    static int targetTag(NodeType type, int row);
    static int distance(DifficultyTag tag, int target);

    std::vector<EnemyCombination> normal_;
    std::vector<EnemyCombination> elite_;
    std::vector<EnemyCombination> boss_;
};

}  // namespace sbire
