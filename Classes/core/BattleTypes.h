#pragma once

#include <string>

namespace ember {

enum class BattlePhase {
    BattleStart,
    PlayerTurn,
    EnemyTurn,
    Victory,
    Defeat,
};

enum class CardType {
    Attack,
    Skill,
    Power,
};

enum class TargetType {
    Self,
    Enemy,
    AllEnemies,
    AllAllies,
    None,
};

enum class StatusType {
    Poison,
    Weak,
    Strength,
};

struct CommandResult {
    bool ok = false;
    std::string reason;

    static CommandResult success() { return {true, {}}; }
    static CommandResult fail(std::string why) { return {false, std::move(why)}; }
};

}  // namespace ember
