// =============================================================================
// 文件：Classes/data/CharacterLibrary.cpp
// 职责：角色定义库实现。
// 说明：提供角色生命、初始牌组、专属机制说明和初始遗物。
// 调用关系：被 RunState、BattleBuilder、ActRunner、角色/地图/结算场景和测试读取。
// =============================================================================

#include "data/CharacterLibrary.h"

#include <vector>

namespace sbire {
namespace {

// 角色静态数据：生命、初始牌组、机制说明、初始遗物。
// 单机与双人选角共用这两份配置，同角色的战斗状态各自创建。
const std::vector<CharacterDef>& buildCharacters() {
    static const std::vector<CharacterDef> kCharacters = {
        {
            CharacterId::LanternKeeper,
            "lantern_keeper",
            "守灯人",
            "壁垒与余烬",
            70,
            "守灯",
            "回合开始时保留一半护盾（向下取整），适合用护盾拖住敌人。",
            {"strike", "strike", "strike", "strike", "defend", "defend", "defend",
             "ember_strike", "ember_veil", "shield_bash"},
            "ember_lamp",
        },
        {
            CharacterId::AshDancer,
            "ash_dancer",
            "灰烬舞者",
            "连击与余烬",
            62,
            "连击",
            "每打出第 3 张牌，对所有敌人造成 3 点伤害。",
            {"spark", "spark", "spark", "spark", "feint", "feint", "feint",
             "flurry", "quick_step", "dance_step"},
            "cinder_bell",
        },
    };
    return kCharacters;
}

}  // namespace

// 场景/测试遍历所有可玩角色。
const std::vector<CharacterDef>& allCharacters() {
    return buildCharacters();
}

// 按 CharacterId 查定义；找不到时回退到第一个角色，避免空引用。
const CharacterDef& characterDef(CharacterId id) {
    for (const auto& def : buildCharacters()) {//这里的auto类型应当是一个struct，CharacterDef类型，内含单个角色的所有信息
        if (def.id == id) {
            return def;
        }
    }
    return buildCharacters().front();
}

std::string characterResourceKey(CharacterId id) {
    return characterDef(id).resourceKey;
}

}  // namespace sbire
