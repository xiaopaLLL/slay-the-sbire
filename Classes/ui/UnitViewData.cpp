#include "ui/UnitViewData.h"

#include "play/GameView.h"
#include "services/ResourcePackManager.h"
#include "ui/GameWidgets.h"

namespace sbireui {
using namespace widgets;

std::vector<UnitViewData> makeUnitViews(const sbire::play::GameView& v) {
    auto& assets = ResourcePackManager::instance();
    std::vector<UnitViewData> units;
    for (int i = 0; i < v.playerCount; ++i) {
        const auto& p = v.players[i];
        UnitViewData data;
        data.id = p.instanceId;
        data.name = (v.team() ? seatName(i, v.self) + " " : "") + roleName(p.role);
        data.isAlly = true;
        data.hp = p.hp;
        data.maxHp = p.maxHp;
        data.block = p.block;
        data.poison = p.poison;
        data.strength = p.strength;
        data.alive = p.hp > 0;
        data.baseImagePath = assets.resolvePieceBaseImage(true);
        data.standeeImagePath =
            assets.resolveCharacterImage(static_cast<sbire::CharacterId>(p.role));
        units.push_back(std::move(data));
    }
    for (int i = 0; i < static_cast<int>(v.enemies.size()); ++i) {
        const auto& enemy = v.enemies[i];
        UnitViewData data;
        data.id = enemy.instanceId;
        data.name = enemy.name;
        data.isBoss = v.boss;
        data.hp = enemy.hp;
        data.maxHp = enemy.maxHp;
        data.block = enemy.block;
        data.poison = enemy.poison;
        data.strength = enemy.strength;
        data.alive = enemy.hp > 0;
        data.intentText = enemy.intent;
        data.intentKind = enemy.kind;
        data.baseImagePath = assets.resolvePieceBaseImage(false);
        data.standeeImagePath = assets.resolveEnemyImageById(enemy.type);
        units.push_back(std::move(data));
    }
    return units;
}

}  // namespace sbireui
