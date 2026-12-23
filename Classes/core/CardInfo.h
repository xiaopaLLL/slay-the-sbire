#pragma once

#include "core/BattleTypes.h"

namespace sbire {

// 卡牌的静态资料。资源服务和控件只读这一份值，不持有战斗实体或效果。
struct CardInfo {
    std::string id;                         // 卡牌库和整局牌组使用的牌种 ID。
    std::string name;                       // 界面和控制台显示的名称。
    int cost = 0;                           // 打出这张牌消耗的能量。
    CardType type = CardType::Attack;       // 攻击、技能或能力等类型。
    TargetType target = TargetType::Enemy;  // 出牌时所需的目标类型。
    std::string imagePath;  // 相对纹理包根目录的插画路径，例如 "images/cards/strike.png"。
    std::string soundPath;  // 相对纹理包根目录的音效路径，例如 "audio/cards/strike.mp3"。
    std::string description;  // 从有序效果列表生成，牌库初始化时计算一次。
    std::string typeName() const;
    bool affordable(int energy) const {
        return cost >= 0 && energy >= cost;
    }
};

}  // namespace sbire
