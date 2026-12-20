#include "ui/UnitViewData.h"

#include <utility>

#include "core/BattleState.h"
#include "core/Enemy.h"
#include "services/ResourcePackManager.h"

namespace sbireui {
namespace {
UnitViewData makeUnit(const sbire::Actor& actor, bool ally) {
    UnitViewData data;
    data.id = actor.id();
    data.hp = actor.hp();
    data.maxHp = actor.maxHp();
    data.block = actor.block();
    data.poison = actor.status(sbire::StatusType::Poison);
    data.strength = actor.status(sbire::StatusType::Strength);
    data.alive = actor.alive();
    data.isAlly = ally;
    data.baseImagePath = ResourcePackManager::instance().resolvePieceBaseImage(ally);
    return data;
}
}  // namespace

std::vector<UnitViewData> makeUnitViews(const sbire::BattleState& state, bool boss) {
    auto& packs = ResourcePackManager::instance();
    auto player = makeUnit(state.player(), true);
    player.name = state.playerName();
    player.standeeImagePath = packs.resolveCharacterImage(state.character());

    std::vector<UnitViewData> units{player};
    for (const auto& enemy : state.enemies()) {
        if (!enemy) continue;
        auto data = makeUnit(*enemy, false);
        data.name = enemy->name();
        data.isBoss = boss;
        data.intentKind = enemy->intent().kind;
        data.intentText = data.alive ? enemy->intent().describe(data.strength) : "已倒下";
        data.standeeImagePath = packs.resolveEnemyImage(*enemy);
        units.push_back(data);
    }
    return units;
}

std::vector<UnitViewData> makeUnitViewsForCoop(const sbire::BattleState& state, bool boss) {
    auto& packs = ResourcePackManager::instance();
    std::vector<UnitViewData> units;
    for (int seat = 0; seat < state.playerCount(); ++seat) {
        const auto& player = state.participant(seat);
        auto data = makeUnit(player.actor, true);
        data.name = player.name;
        data.standeeImagePath = packs.resolveCharacterImage(player.character);
        units.push_back(std::move(data));
    }
    for (const auto& enemy : state.enemies()) {
        if (!enemy) continue;
        auto data = makeUnit(*enemy, false);
        data.name = enemy->name();
        data.isBoss = boss;
        data.intentKind = enemy->intent().kind;
        data.intentText = data.alive ? enemy->intent().describe(data.strength) : "已倒下";
        data.standeeImagePath = packs.resolveEnemyImage(*enemy);
        units.push_back(std::move(data));
    }
    return units;
}
}  // namespace sbireui
