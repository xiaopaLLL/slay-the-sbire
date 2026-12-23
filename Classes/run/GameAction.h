#pragma once

#include <string>
#include <variant>

namespace sbire {

// 身份由本地入口或连接决定。手牌按本次入手编号识别，目标按本场实例 ID 识别。
struct ChooseNode {
    int node;
};
struct PlayCard {
    int token;
    std::string targetId;
};
struct EndTurn {};
struct ResumeTurn {};
struct ChooseCard {
    int index;
};
struct SkipCard {};
struct ChooseRelic {
    int index;
};
struct Rest {
    int target;
};
struct LeaveRoom {};

using GameAction = std::variant<ChooseNode, PlayCard, EndTurn, ResumeTurn, ChooseCard, SkipCard,
                                ChooseRelic, Rest, LeaveRoom>;

}  // namespace sbire
