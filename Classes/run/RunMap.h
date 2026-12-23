#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sbire {

enum class NodeType {
    Start,
    Battle,
    Elite,
    Rest,
    Treasure,
    Boss,
};

struct MapNode {
    int id = -1;
    int row = 0;        // 0 = 起点；1..rows = 普通层；rows+1 = Boss
    int column = 0;     // 0..columns-1
    NodeType type = NodeType::Battle;
    std::vector<int> next;
    std::vector<int> parents;
    bool visited = false;
};

// 地图生成参数。默认值尽量贴近 StS1：
// 7 列、15 层、6 条路径、每节点最多 3 个分叉。
struct MapConfig {
    int rows = 15;            // 普通层数；0 是起点，rows+1 是 Boss
    int columns = 7;
    int paths = 6;
    int maxOutDegree = 3;
    int maxInDegree = 3;
    int treasureRow = -1;     // -1 = rows*3/5（默认 9）
    int preBossRestRow = -1;  // -1 = rows（默认 15）
    int maxAttempts = 80;
};

// 一层（Act）的分支地图。
// 生成规则：StS 式随机游走 + 不交叉 + 合并去重 + 固定行/配额分配。
class RunMap {
public:
    RunMap();

    static RunMap generate(std::uint32_t seed = 12345, const MapConfig& config = MapConfig{});

    const std::vector<MapNode>& nodes() const {
        return nodes_;
    }
    const MapNode& node(int id) const;

    int currentNode() const {
        return route_.empty() ? -1 : route_.back();
    }
    const std::vector<int>& route() const {
        return route_;
    }
    std::vector<int> available() const;
    bool canEnter(int id) const;
    void enter(int id);

    bool bossVisited() const;
    int bossNodeId() const;
    int startNodeId() const;

    int rows() const {
        return rows_;
    }
    int columns() const {
        return columns_;
    }
    int bossRow() const {
        return rows_ + 1;
    }
    std::uint32_t seed() const {
        return seed_;
    }

    // 生成后自检：连通性、度数、交叉、固定行、配额。
    bool validate(std::string* reason = nullptr) const;

    static std::string nodeTypeName(NodeType type);

private:
    static RunMap makeFallback(const MapConfig& config, std::uint32_t seed);

    std::vector<MapNode> nodes_;
    std::vector<int> route_;
    int rows_ = 15;
    int columns_ = 7;
    int maxOutDegree_ = 3;
    int maxInDegree_ = 3;
    int treasureRow_ = 9;
    int preBossRestRow_ = 15;
    std::uint32_t seed_ = 0;
};

}  // namespace sbire
