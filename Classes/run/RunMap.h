#pragma once

#include <string>
#include <vector>

namespace sbire {

enum class NodeType {
    Battle,
    Elite,
    Rest,
    Treasure,
    Boss,
};

struct MapNode {
    int id = -1;
    int row = 0;
    float column = 0.5f;  // 0..1，供 UI 布局
    NodeType type = NodeType::Battle;
    std::vector<int> next;
    bool visited = false;
};

// 一层（Act）的单条直线地图：战斗 → 精英 → 宝箱 → 营火 → 首领。
// 每一步只有一个可选节点，不存在分支。
class RunMap {
public:
    RunMap();

    static RunMap generate();

    const std::vector<MapNode>& nodes() const {
        return nodes_;
    }
    const MapNode& node(int id) const;

    int currentNode() const {
        return current_;
    }
    std::vector<int> available() const;
    bool canEnter(int id) const;
    void enter(int id);

    bool bossVisited() const;
    int bossNodeId() const;

    static std::string nodeTypeName(NodeType type);

private:
    std::vector<MapNode> nodes_;
    int current_ = -1;
};

}  // namespace sbire
