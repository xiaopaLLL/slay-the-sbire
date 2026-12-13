#include "data/CharacterLibrary.h"

#include <vector>

namespace sbire {
namespace {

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
            {"strike", "strike", "strike", "strike", "strike", "defend", "defend", "defend",
             "defend", "ember_strike"},
            "ember_lamp",
        },
    };
    return kCharacters;
}

}  // namespace

const std::vector<CharacterDef>& allCharacters() {
    return buildCharacters();
}

// 按 ID 查找角色，找不到时返回角色库第一项。
const CharacterDef& characterDef(CharacterId id) {
    for (const auto& def : buildCharacters()) {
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
