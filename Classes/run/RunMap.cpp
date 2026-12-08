#include "run/RunMap.h"

#include <algorithm>
#include <vector>

namespace ember {
namespace {

MapNode makeNode(int id, int row, float column, NodeType type, std::vector<int> next) {
    MapNode node;
    node.id = id;
    node.row = row;
    node.column = column;
    node.type = type;
    node.next = std::move(next);
    return node;
}

}  // namespace

RunMap::RunMap() = default;

RunMap RunMap::generate() {
    RunMap map;
    map.nodes_ = {
        makeNode(0, 0, 0.50f, NodeType::Battle, {1}),
        makeNode(1, 1, 0.50f, NodeType::Elite, {2}),
        makeNode(2, 2, 0.50f, NodeType::Treasure, {3}),
        makeNode(3, 3, 0.50f, NodeType::Rest, {4}),
        makeNode(4, 4, 0.50f, NodeType::Boss, {}),
    };
    return map;
}

const MapNode& RunMap::node(int id) const {
    for (const auto& node : nodes_) {
        if (node.id == id) {
            return node;
        }
    }
    return nodes_.front();
}

std::vector<int> RunMap::available() const {
    std::vector<int> result;
    if (current_ < 0) {
        for (const auto& node : nodes_) {
            if (node.row == 0 && !node.visited) {
                result.push_back(node.id);
            }
        }
        return result;
    }

    for (int id : node(current_).next) {
        if (id >= 0 && id < static_cast<int>(nodes_.size()) && !nodes_[id].visited) {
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
    current_ = id;
    nodes_[id].visited = true;
}

bool RunMap::bossVisited() const {
    const int boss = bossNodeId();
    return boss >= 0 && nodes_[boss].visited;
}

int RunMap::bossNodeId() const {
    for (const auto& node : nodes_) {
        if (node.type == NodeType::Boss) {
            return node.id;
        }
    }
    return -1;
}

std::string RunMap::nodeTypeName(NodeType type) {
    switch (type) {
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

}  // namespace ember
