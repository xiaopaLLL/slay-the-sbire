// =============================================================================
// 文件：Classes/run/RunMap.cpp
// 职责：单层分支地图生成与查询。
// 说明：按 StS1 的思路生成 6 条随机游走路径：7 列、15 层、每步最多横移 1 列、
//       边不交叉、节点合并去重、起点最多 3 个分叉、终点合并到唯一 Boss。
//       拓扑完成后再按固定行 + 配额分配房间类型，并做结构校验。
// 调用关系：GameSession 生成地图并提交移动，MapScene 和 ActRunner 读取路线。
// =============================================================================

#include "run/RunMap.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <queue>
#include <string>
#include <utility>
#include <vector>

#include "core/Rng.h"

namespace sbire {
namespace {

int clampInt(int value, int low, int high) {
    return std::max(low, std::min(value, high));
}

bool contains(const std::vector<int>& values, int value) {
    return std::find(values.begin(), values.end(), value) != values.end();
}

// 生成期间的可变地图。节点 ID 就是 nodes 下标；lookup 负责按 (row,column) 合并。
struct Builder {
    std::vector<MapNode> nodes;
    std::map<std::pair<int, int>, int> lookup;

    int addNode(int row, int column, NodeType type) {
        MapNode node;
        node.id = static_cast<int>(nodes.size());
        node.row = row;
        node.column = column;
        node.type = type;
        lookup[{row, column}] = node.id;// 记录 (row,column) -> id 的映射，便于合并。
        nodes.push_back(node);
        return node.id;
    }

    int getOrCreate(int row, int column) {
        const auto it = lookup.find({row, column});
        if (it != lookup.end()) {//迭代器不等于 end，说明找到了对应的节点，直接返回其 ID。
            return it->second;
        }
        return addNode(row, column, NodeType::Battle);
    }

    int findNode(int row, int column) const {
        const auto it = lookup.find({row, column});
        return it == lookup.end() ? -1 : it->second;
    }

    bool hasEdge(int from, int to) const {
        return contains(nodes[from].next, to);
    }

    void addEdge(int from, int to) {
        if (from < 0 || to < 0 || from >= static_cast<int>(nodes.size()) ||
            to >= static_cast<int>(nodes.size()) || hasEdge(from, to)) {
            return;
        }
        nodes[from].next.push_back(to);
        nodes[to].parents.push_back(from);
    }

    int outDegree(int id) const {
        return static_cast<int>(nodes[id].next.size());
    }

    int inDegree(int id) const {
        return static_cast<int>(nodes[id].parents.size());
    }

    // 新边 (srcCol -> dstCol) 是否与同层已有边交叉。
    bool crosses(int srcRow, int srcCol, int dstCol) const {
        for (const auto& node : nodes) {
            if (node.row != srcRow) {
                continue;
            }
            for (int to : node.next) {
                if (nodes[to].row != srcRow + 1) {
                    continue;
                }
                const int otherSrc = node.column;
                const int otherDst = nodes[to].column;
                if ((srcCol < otherSrc && dstCol > otherDst) ||
                    (srcCol > otherSrc && dstCol < otherDst)) {
                    return true;
                }
            }
        }
        return false;
    }

    // 原版规则：若新一步会与邻居交叉，就贴到邻居的目标列。
    int snapTarget(int srcRow, int srcCol, int dstCol) const {
        for (const auto& node : nodes) {
            if (node.row != srcRow) {
                continue;
            }
            for (int to : node.next) {
                if (nodes[to].row != srcRow + 1) {
                    continue;
                }
                const int otherSrc = node.column;
                const int otherDst = nodes[to].column;
                if ((srcCol < otherSrc && dstCol > otherDst) ||
                    (srcCol > otherSrc && dstCol < otherDst)) {
                    return otherDst;
                }
            }
        }
        return dstCol;
    }
};

// 前两条路径从不同列出发；起点最多 3 个孩子，所以初始列最多 3 个。
std::vector<int> chooseInitialColumns(Rng& rng, int columns) {
    std::vector<int> pool;
    for (int column = 1; column < columns - 1; ++column) {
        pool.push_back(column);
    }
    if (pool.size() < 2) {
        pool.clear();
        for (int column = 0; column < columns; ++column) {
            pool.push_back(column);
        }
    }
    std::shuffle(pool.begin(), pool.end(), rng.engine());
    if (pool.size() > 3) {
        pool.resize(3);
    }
    return pool;
}

// 50% 直行、25% 左、25% 右；失败时按顺序尝试剩余方向。
std::vector<int> directionOrder(Rng& rng) {
    const int roll = rng.nextInt(0, 99);
    if (roll < 50) {
        return {0, -1, 1};
    }
    if (roll < 75) {
        return {-1, 0, 1};
    }
    return {1, 0, -1};
}

// 原版规则：与共同祖先相距不足 3 行的合并要重掷。
// 起点 (row 0) 的共享允许，否则 6 条路径无法从 3 个起点分支展开。
bool mergeTooSoon(const std::vector<int>& currentSequence, int next, int row,
                  const std::vector<std::vector<int>>& previousSequences, const Builder& builder) {
    for (const auto& previous : previousSequences) {
        if (!contains(previous, next)) {
            continue;
        }

        int commonRow = -1;
        for (auto it = currentSequence.rbegin(); it != currentSequence.rend(); ++it) {
            if (contains(previous, *it)) {
                commonRow = builder.nodes[*it].row;
                break;
            }
        }

        if (commonRow > 0 && row - commonRow < 3) {
            return true;
        }
    }
    return false;
}

// 生成 6 条路径：起点 -> 每层最多横移 1 列 -> Boss。
// 每条路径记录节点序列，供“合并过早”判断使用。
bool buildTopology(Builder& builder, const MapConfig& config, Rng& rng, int& startId,
                   int& bossId) {
    startId = builder.addNode(0, config.columns / 2, NodeType::Start);// 起点固定在中间列，便于分叉。
    bossId = builder.addNode(config.rows + 1, config.columns / 2, NodeType::Boss);// Boss 固定在中间列，便于合并。

    const auto initialColumns = chooseInitialColumns(rng, config.columns);// 前两条路径从不同列出发，最多 3 个起点。
    if (initialColumns.size() < 2) {
        return false;
    }

    std::vector<std::vector<int>> sequences;

    for (int path = 0; path < config.paths; ++path) {// 生成每条路径的节点序列,只生成到 Boss 之前的普通层，Boss 节点在最后统一连接。
        // 前两条路径从不同列开始，后续路径从 3 个初始列中随机选。
        const int initialIndex =    
            path < 2 ? path : rng.nextInt(0, static_cast<int>(initialColumns.size()) - 1);
        int column = initialColumns[static_cast<std::size_t>(initialIndex)];
        int previous = startId;
        std::vector<int> sequence{startId};
        bool pathOk = true;

        for (int row = 1; row <= config.rows; ++row) {// 生成每层的节点，按方向尝试，失败时再尝试剩余方向。
            bool added = false;
            const auto directions = directionOrder(rng);

            for (int direction : directions) {
                int nextColumn = clampInt(column + direction, 0, config.columns - 1);// 先按方向尝试，失败时再尝试剩余方向。
                nextColumn = builder.snapTarget(row - 1, column, nextColumn);// 原版规则：若新一步会与邻居交叉，就贴到邻居的目标列。
                if (nextColumn < 0 || nextColumn >= config.columns) {// 超出边界，尝试下一个方向。
                    continue;
                }

                const int next = builder.getOrCreate(row, nextColumn);// 先尝试按方向生成新节点，若已存在则复用。
                if (next == previous) {// 防止意外复用同一个节点
                    continue;
                }

                // 已存在的边表示这条路径沿着已有路线走，不增加度数，也不触发“合并过早”重掷。
                const bool existingEdge = builder.hasEdge(previous, next);
                if (!existingEdge) {
                    if (builder.outDegree(previous) >= config.maxOutDegree) {// 超过最大出度，尝试下一个方向。
                        continue;
                    }
                    if (builder.inDegree(next) >= config.maxInDegree) {// 超过最大入度，尝试下一个方向。
                        continue;
                    }
                    if (mergeTooSoon(sequence, next, row, sequences, builder)) {// 与共同祖先相距不足 3 行的合并要重掷，尝试下一个方向。
                        continue;
                    }
                }

                builder.addEdge(previous, next);
                sequence.push_back(next);// 记录路径序列，供“合并过早”判断使用。
                previous = next;
                column = nextColumn;
                added = true;
                break;
            }

            if (!added) {
                pathOk = false;// 这条路径失败，放弃后续行，尝试下一条路径。
                break;
            }
        }

        if (!pathOk) {
            return false;
        }

        builder.addEdge(previous, bossId);// 每条路径的终点都连接到 Boss 节点。节点的 next 向量是在添加边时增长的，Boss 节点的 parents 向量也会相应增长。
        sequence.push_back(bossId);
        sequences.push_back(std::move(sequence));
    }

    // 起点必须真正分叉；所有节点必须可达且都能到 Boss。
    if (builder.outDegree(startId) < 2 || builder.outDegree(startId) > config.maxOutDegree) {// 起点必须真正分叉，且不超过最大出度。
        return false;
    }
    if (builder.inDegree(bossId) < 2) {// Boss 必须有多个父节点，保证至少两条路径到达 Boss。
        return false;
    }

    // 从起点沿正向边遍历，确认每个节点都能从起点到达。
    const int nodeCount = static_cast<int>(builder.nodes.size());
    std::vector<char> reachable(static_cast<std::size_t>(nodeCount), 0);
    std::queue<int> queue;
    reachable[static_cast<std::size_t>(startId)] = 1;// 标记起点为可达
    queue.push(startId);
    while (!queue.empty()) {
        const int current = queue.front();
        queue.pop();
        for (int next : builder.nodes[current].next) {// 遍历当前节点的所有子节点，next在添加边时增长的，表示当前节点的所有子节点。
            if (!reachable[static_cast<std::size_t>(next)]) {// 如果子节点还没有被标记为可达，则标记为可达并加入队列继续遍历
                reachable[static_cast<std::size_t>(next)] = 1;// 标记子节点为可达
                queue.push(next);// 将子节点加入队列，继续遍历其子节点
            }
        }
    }
    for (char value : reachable) {
        if (!value) {// 存在起点无法到达的孤立节点，地图无效。
            return false;
        }
    }

    // 从 Boss 沿反向父节点遍历，确认每个节点最终都能走到 Boss。
    std::vector<char> reachesBoss(static_cast<std::size_t>(nodeCount), 0);
    reachesBoss[static_cast<std::size_t>(bossId)] = 1;
    queue.push(bossId);
    while (!queue.empty()) {
        const int current = queue.front();
        queue.pop();
        for (int parent : builder.nodes[current].parents) {// 遍历当前节点的所有父节点，parents在添加边时增长的，表示当前节点的所有父节点。
            if (!reachesBoss[static_cast<std::size_t>(parent)]) {// 如果父节点还没有被标记为能到达 Boss，则标记为能到达 Boss 并加入队列继续遍历
                reachesBoss[static_cast<std::size_t>(parent)] = 1;// 标记父节点为能到达 Boss
                queue.push(parent);// 将父节点加入队列，继续遍历其父节点
            }
        }
    }
    for (char value : reachesBoss) {
        if (!value) {// 存在无法到达 Boss 的节点，地图无效。
            return false;
        }
    }

    // 统计有多个父节点的中间节点，作为路线汇合点；至少需要 2 个，避免路线完全平行。
    int mergeCount = 0;
    for (const auto& node : builder.nodes) {
        if (node.id != bossId && node.parents.size() >= 2) {
            ++mergeCount;
        }
    }
    if (mergeCount < 2) {
        return false;
    }
    return mergeCount >= 2;
}

bool sameTypeParent(const Builder& builder, int nodeId, NodeType type) {// 检查父节点是否有相同类型，避免连续同类型节点。
    for (int parent : builder.nodes[nodeId].parents) {
        if (builder.nodes[parent].type == type) {
            return true;
        }
    }
    return false;
}

bool sameTypeSibling(const Builder& builder, int nodeId, NodeType type) {// 检查兄弟节点是否有相同类型，避免连续同类型节点。
    for (int parent : builder.nodes[nodeId].parents) {
        for (int sibling : builder.nodes[parent].next) {
            if (sibling != nodeId && builder.nodes[sibling].type == type) {
                return true;
            }
        }
    }
    return false;
}

// 房间类型分配：固定行 -> 精英配额 -> 营火配额 -> 剩余战斗。
bool assignRoomTypes(Builder& builder, const MapConfig& config, Rng& rng, int startId,
                     int bossId) {
    const int nodeCount = static_cast<int>(builder.nodes.size());
    std::vector<char> fixed(static_cast<std::size_t>(nodeCount), 0);

    builder.nodes[startId].type = NodeType::Start;
    builder.nodes[bossId].type = NodeType::Boss;
    fixed[static_cast<std::size_t>(startId)] = 1;
    fixed[static_cast<std::size_t>(bossId)] = 1;

    const int treasureRow = config.treasureRow;
    const int preBossRestRow = config.preBossRestRow;

    for (auto& node : builder.nodes) {
        if (node.row == 1) {
            node.type = NodeType::Battle;
            fixed[static_cast<std::size_t>(node.id)] = 1;
        } else if (node.row == treasureRow) {
            node.type = NodeType::Treasure;
            fixed[static_cast<std::size_t>(node.id)] = 1;
        } else if (node.row == preBossRestRow) {
            node.type = NodeType::Rest;
            fixed[static_cast<std::size_t>(node.id)] = 1;
        }
    }

    std::vector<int> openNodes;
    for (const auto& node : builder.nodes) {
        if (!fixed[static_cast<std::size_t>(node.id)]) {
            openNodes.push_back(node.id);
        }
    }
    if (openNodes.empty()) {
        return false;
    }

    const int openCount = static_cast<int>(openNodes.size());
    const int eliteTarget = clampInt(openCount * 10 / 100, 2, openCount);
    const int restTarget = clampInt(openCount * 12 / 100, 2, openCount);

    auto canAssign = [&](int nodeId, NodeType type) {
        const MapNode& node = builder.nodes[nodeId];
        if (node.row < 6) {
            return false;
        }
        if (type == NodeType::Elite && node.row > config.rows - 1) {
            return false;
        }
        if (type == NodeType::Rest && node.row > config.rows - 2) {
            return false;
        }
        if (sameTypeParent(builder, nodeId, type)) {
            return false;
        }
        // 如果子节点已经是同类型，本节点再设成该类型会造成“紧接同类型父节点”。
        for (int child : node.next) {
            if (builder.nodes[child].type == type) {
                return false;
            }
        }
        if (sameTypeSibling(builder, nodeId, type)) {
            return false;
        }
        return true;
    };

    auto assignSpecial = [&](NodeType type, int target) {
        std::vector<int> candidates;
        for (int id : openNodes) {
            if (builder.nodes[id].type == NodeType::Battle && canAssign(id, type)) {
                candidates.push_back(id);
            }
        }
        std::shuffle(candidates.begin(), candidates.end(), rng.engine());

        int assigned = 0;
        for (int id : candidates) {
            if (assigned >= target) {
                break;
            }
            if (builder.nodes[id].type != NodeType::Battle || !canAssign(id, type)) {
                continue;
            }
            builder.nodes[id].type = type;
            ++assigned;
        }
        return assigned;
    };

    if (assignSpecial(NodeType::Elite, eliteTarget) < 2) {
        return false;
    }
    if (assignSpecial(NodeType::Rest, restTarget) < 2) {
        return false;
    }

    // 剩余未分配节点保持默认的 Battle 类型。
    return true;
}

MapConfig normalizeConfig(MapConfig config) {
    config.rows = std::max(6, config.rows);
    config.columns = std::max(3, config.columns);
    config.paths = std::max(2, config.paths);
    config.maxOutDegree = std::max(1, config.maxOutDegree);
    config.maxInDegree = std::max(1, config.maxInDegree);

    if (config.treasureRow < 2 || config.treasureRow >= config.rows) {
        config.treasureRow = std::max(2, config.rows * 3 / 5);
    }
    if (config.preBossRestRow < 2 || config.preBossRestRow > config.rows) {
        config.preBossRestRow = config.rows;
    }
    if (config.treasureRow == config.preBossRestRow) {
        config.treasureRow = std::max(2, config.preBossRestRow - 1);
    }
    config.maxAttempts = std::max(1, config.maxAttempts);
    return config;
}

}  // namespace

RunMap::RunMap() = default;

// 生成失败时的兜底：两条相邻车道 + 两个合并点，保证至少能玩、结构合法。
RunMap RunMap::makeFallback(const MapConfig& config, std::uint32_t seed) {
    Builder builder;
    const int startId = builder.addNode(0, config.columns / 2, NodeType::Start);
    const int bossId = builder.addNode(config.rows + 1, config.columns / 2, NodeType::Boss);

    const int left = clampInt(config.columns / 2 - 1, 0, config.columns - 1);
    const int right = clampInt(config.columns / 2, 0, config.columns - 1);
    const int laneLeft = left == right ? clampInt(right + 1, 0, config.columns - 1) : left;
    const int laneRight = laneLeft == right ? clampInt(laneLeft - 1, 0, config.columns - 1) : right;

    for (int row = 1; row <= config.rows; ++row) {
        builder.getOrCreate(row, laneLeft);
        builder.getOrCreate(row, laneRight);
    }

    builder.addEdge(startId, builder.findNode(1, laneLeft));
    builder.addEdge(startId, builder.findNode(1, laneRight));

    for (int row = 1; row < config.rows; ++row) {
        builder.addEdge(builder.findNode(row, laneLeft), builder.findNode(row + 1, laneLeft));
        builder.addEdge(builder.findNode(row, laneRight), builder.findNode(row + 1, laneRight));
    }

    const int merge1 = clampInt(config.rows * 3 / 5, 2, config.rows - 1);
    const int merge2 = clampInt(merge1 + 4, merge1 + 1, config.rows - 1);
    builder.addEdge(builder.findNode(merge1 - 1, laneLeft), builder.findNode(merge1, laneRight));
    builder.addEdge(builder.findNode(merge2 - 1, laneRight), builder.findNode(merge2, laneLeft));

    builder.addEdge(builder.findNode(config.rows, laneLeft), bossId);
    builder.addEdge(builder.findNode(config.rows, laneRight), bossId);

    for (auto& node : builder.nodes) {
        if (node.row == 0) {
            node.type = NodeType::Start;
        } else if (node.row == config.rows + 1) {
            node.type = NodeType::Boss;
        } else if (node.row == 1) {
            node.type = NodeType::Battle;
        } else if (node.row == config.treasureRow) {
            node.type = NodeType::Treasure;
        } else if (node.row == config.preBossRestRow) {
            node.type = NodeType::Rest;
        } else {
            node.type = NodeType::Battle;
        }
    }

    // 兜底图也放 2 个精英和 2 个营火，保证奖励节奏。
    const int eliteRow1 = clampInt(6, 2, config.rows - 1);
    const int eliteRow2 = clampInt(10, eliteRow1 + 1, config.rows - 1);
    if (builder.nodes[builder.findNode(eliteRow1, laneLeft)].type == NodeType::Battle) {
        builder.nodes[builder.findNode(eliteRow1, laneLeft)].type = NodeType::Elite;
    }
    if (builder.nodes[builder.findNode(eliteRow2, laneRight)].type == NodeType::Battle) {
        builder.nodes[builder.findNode(eliteRow2, laneRight)].type = NodeType::Elite;
    }

    RunMap map;
    map.nodes_ = std::move(builder.nodes);
    map.rows_ = config.rows;
    map.columns_ = config.columns;
    map.maxOutDegree_ = config.maxOutDegree;
    map.maxInDegree_ = config.maxInDegree;
    map.treasureRow_ = config.treasureRow;
    map.preBossRestRow_ = config.preBossRestRow;
    map.seed_ = seed;
    return map;
}


// 生成主入口：最多尝试 maxAttempts 次；每次失败换一个子种子重试。
RunMap RunMap::generate(std::uint32_t seed, const MapConfig& config) {
    const MapConfig cfg = normalizeConfig(config);

    for (int attempt = 0; attempt < cfg.maxAttempts; ++attempt) {
        const std::uint32_t attemptSeed =
            seed + static_cast<std::uint32_t>(attempt) * 2654435761u;
        Rng topologyRng(attemptSeed);

        Builder builder;
        int startId = -1;
        int bossId = -1;
        if (!buildTopology(builder, cfg, topologyRng, startId, bossId)) {
            continue;
        }

        Rng typeRng(attemptSeed ^ 0x9e3779b9u);
        if (!assignRoomTypes(builder, cfg, typeRng, startId, bossId)) {
            continue;
        }

        RunMap map;
        map.nodes_ = std::move(builder.nodes);
        map.rows_ = cfg.rows;
        map.columns_ = cfg.columns;
        map.maxOutDegree_ = cfg.maxOutDegree;
        map.maxInDegree_ = cfg.maxInDegree;
        map.treasureRow_ = cfg.treasureRow;
        map.preBossRestRow_ = cfg.preBossRestRow;
        map.seed_ = seed;

        std::string reason;
        if (map.validate(&reason)) {
            return map;
        }
    }

    return RunMap::makeFallback(cfg, seed);
}

const MapNode& RunMap::node(int id) const {
    for (const auto& node : nodes_) {
        if (node.id == id) {
            return node;
        }
    }
    return nodes_.front();
}

// 起点只有一个；进入后返回当前节点的所有未访问后继。
std::vector<int> RunMap::available() const {
    std::vector<int> result;
    if (nodes_.empty()) {
        return result;
    }

    if (currentNode() < 0) {
        const int start = startNodeId();
        if (start >= 0 && !nodes_[static_cast<std::size_t>(start)].visited) {
            result.push_back(start);
        }
        return result;
    }

    for (int id : node(currentNode()).next) {
        if (id >= 0 && id < static_cast<int>(nodes_.size()) &&
            !nodes_[static_cast<std::size_t>(id)].visited) {
            result.push_back(id);
        }
    }
    return result;
}

bool RunMap::canEnter(int id) const {
    const auto options = available();
    return std::find(options.begin(), options.end(), id) != options.end();
}

void RunMap::enter(int id) {
    if (!canEnter(id)) {
        return;
    }
    route_.push_back(id);
    nodes_[static_cast<std::size_t>(id)].visited = true;
}

bool RunMap::bossVisited() const {
    const int boss = bossNodeId();
    return boss >= 0 && nodes_[static_cast<std::size_t>(boss)].visited;
}

int RunMap::bossNodeId() const {
    for (const auto& node : nodes_) {
        if (node.type == NodeType::Boss) {
            return node.id;
        }
    }
    return -1;
}

int RunMap::startNodeId() const {
    for (const auto& node : nodes_) {
        if (node.type == NodeType::Start) {
            return node.id;
        }
    }
    return -1;
}

// 结构自检：连通、度数、边不交叉、固定行、配额、特殊节点位置。
bool RunMap::validate(std::string* reason) const {
    auto fail = [&](const std::string& why) {
        if (reason != nullptr) {
            *reason = why;
        }
        return false;
    };

    if (nodes_.empty()) {
        return fail("地图为空");
    }

    int startCount = 0;
    int bossCount = 0;
    for (const auto& node : nodes_) {
        if (node.type == NodeType::Start) {
            ++startCount;
        }
        if (node.type == NodeType::Boss) {
            ++bossCount;
        }
    }
    if (startCount != 1) {
        return fail("起点数量不是 1");
    }
    if (bossCount != 1) {
        return fail("Boss 数量不是 1");
    }

    const int startId = startNodeId();
    const int bossId = bossNodeId();
    if (startId < 0 || bossId < 0) {
        return fail("缺少起点或 Boss");
    }

    for (const auto& node : nodes_) {
        if (node.id < 0 || node.id >= static_cast<int>(nodes_.size())) {
            return fail("节点 ID 越界");
        }
        for (int next : node.next) {
            if (next < 0 || next >= static_cast<int>(nodes_.size())) {
                return fail("next 越界");
            }
            if (!contains(nodes_[static_cast<std::size_t>(next)].parents, node.id)) {
                return fail("next/parents 不一致");
            }
        }
        for (int parent : node.parents) {
            if (parent < 0 || parent >= static_cast<int>(nodes_.size())) {
                return fail("parent 越界");
            }
            if (!contains(nodes_[static_cast<std::size_t>(parent)].next, node.id)) {
                return fail("parent/next 不一致");
            }
        }

        if (node.type == NodeType::Start) {
            if (!node.parents.empty()) {
                return fail("起点有父节点");
            }
            if (node.next.empty() || static_cast<int>(node.next.size()) > maxOutDegree_) {
                return fail("起点出度不合法");
            }
        } else if (node.type == NodeType::Boss) {
            if (!node.next.empty()) {
                return fail("Boss 有后继");
            }
            if (node.parents.empty()) {
                return fail("Boss 没有父节点");
            }
        } else {
            if (node.parents.empty() ||
                static_cast<int>(node.parents.size()) > maxInDegree_) {
                return fail("普通节点入度不合法");
            }
            if (node.next.empty() ||
                static_cast<int>(node.next.size()) > maxOutDegree_) {
                return fail("普通节点出度不合法");
            }
        }
    }

    // 边不交叉：同一行按源列排序后，目标列必须非递减。
    for (int row = 0; row <= rows_; ++row) {
        std::vector<std::pair<int, int>> edges;
        for (const auto& node : nodes_) {
            if (node.row != row) {
                continue;
            }
            for (int next : node.next) {
                if (nodes_[static_cast<std::size_t>(next)].row == row + 1) {
                    edges.emplace_back(node.column, nodes_[static_cast<std::size_t>(next)].column);
                }
            }
        }
        std::sort(edges.begin(), edges.end());
        for (std::size_t i = 1; i < edges.size(); ++i) {
            if (edges[i].second < edges[i - 1].second) {
                return fail("存在交叉边");
            }
        }
    }

    // 连通性：起点可达所有节点，所有节点可达 Boss。
    std::vector<char> reachable(nodes_.size(), 0);
    std::queue<int> queue;
    reachable[static_cast<std::size_t>(startId)] = 1;
    queue.push(startId);
    while (!queue.empty()) {
        const int current = queue.front();
        queue.pop();
        for (int next : nodes_[static_cast<std::size_t>(current)].next) {
            if (!reachable[static_cast<std::size_t>(next)]) {
                reachable[static_cast<std::size_t>(next)] = 1;
                queue.push(next);
            }
        }
    }
    for (char value : reachable) {
        if (!value) {
            return fail("存在从起点不可达的节点");
        }
    }

    std::vector<char> reachesBoss(nodes_.size(), 0);
    reachesBoss[static_cast<std::size_t>(bossId)] = 1;
    queue.push(bossId);
    while (!queue.empty()) {
        const int current = queue.front();
        queue.pop();
        for (int parent : nodes_[static_cast<std::size_t>(current)].parents) {
            if (!reachesBoss[static_cast<std::size_t>(parent)]) {
                reachesBoss[static_cast<std::size_t>(parent)] = 1;
                queue.push(parent);
            }
        }
    }
    for (char value : reachesBoss) {
        if (!value) {
            return fail("存在无法到达 Boss 的节点");
        }
    }

    int mergeCount = 0;
    int eliteCount = 0;
    int restCount = 0;
    for (const auto& node : nodes_) {
        if (node.id != bossId && node.parents.size() >= 2) {
            ++mergeCount;
        }
        if (node.type == NodeType::Elite) {
            ++eliteCount;
            if (node.row < 6) {
                return fail("精英出现在前 5 层");
            }
            if (sameTypeParent(Builder{nodes_, {}}, node.id, NodeType::Elite)) {
                return fail("精英紧接同类型父节点");
            }
        }
        if (node.type == NodeType::Rest) {
            ++restCount;
            const bool fixedPreBoss = node.row == preBossRestRow_;
            if (!fixedPreBoss && (node.row < 6 || node.row > rows_ - 2)) {
                return fail("营火位置不合法");
            }
            if (sameTypeParent(Builder{nodes_, {}}, node.id, NodeType::Rest)) {
                return fail("营火紧接同类型父节点");
            }
        }
    }
    if (mergeCount < 2) {
        return fail("合并节点不足 2 个");
    }
    if (eliteCount < 2) {
        return fail("精英数量不足 2 个");
    }
    if (restCount < 2) {
        return fail("营火数量不足 2 个");
    }

    // 固定行：第 1 层战斗、宝箱行宝箱、Boss 前营火。
    for (const auto& node : nodes_) {
        if (node.row == 1 && node.type != NodeType::Battle) {
            return fail("第一层不是战斗");
        }
        if (node.row == treasureRow_ && node.type != NodeType::Treasure) {
            return fail("宝箱行不是宝箱");
        }
        if (node.row == preBossRestRow_ && node.type != NodeType::Rest) {
            return fail("Boss 前不是营火");
        }
    }

    if (reason != nullptr) {
        reason->clear();
    }
    return true;
}

std::string RunMap::nodeTypeName(NodeType type) {
    switch (type) {
        case NodeType::Start:
            return "起点";
        case NodeType::Battle:
            return "战斗";
        case NodeType::Elite:
            return "精英";
        case NodeType::Rest:
            return "营火";
        case NodeType::Treasure:
            return "宝箱";
        case NodeType::Boss:
            return "首领";
    }
    return "未知";
}

}  // namespace sbire
