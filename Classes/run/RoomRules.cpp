#include "run/RoomRules.h"

#include <algorithm>

#include "data/CardLibrary.h"
#include "data/RelicLibrary.h"

namespace sbire::rooms {
namespace {

const char* label(int seat) {
    return seat == 0 ? "甲" : "乙";
}

bool inPool(const ItemIds& pool, int index) {
    return index >= 0 && index < static_cast<int>(pool.size());
}

}  // namespace

int resolveVote(const Picks& votes, Rng& draws, std::string& notice) {
    const int a = *votes.bySeat[0];
    if (!votes.bySeat[1]) {
        notice.clear();
        return a;
    }
    const int b = *votes.bySeat[1];
    const int id = (a == b || draws.nextInt(0, 1) == 0) ? a : b;
    notice = a == b ? "一致选择节点 " + std::to_string(id)
                    : "甲投 " + std::to_string(a) + "，乙投 " + std::to_string(b) + "，抽中节点 " +
                          std::to_string(id);
    return id;
}

void rest(Party& party, const Picks& targets, std::string& notice) {
    std::array<int, kMaxPlayers> restored{};
    for (const auto target : targets.bySeat) {
        if (!target || *target < 0)
            continue;
        auto& player = party.at(*target);
        // 两人照料同一人时第二次按新的缺血量计算。
        const int amount = player.restHealAmount();
        player.heal(amount);
        restored[*target] += amount;
    }
    notice = std::string(party.size() == 1 ? "休息恢复 +" : "休息恢复    甲 +") +
             std::to_string(restored[0]);
    if (party.size() > 1)
        notice += "    乙 +" + std::to_string(restored[1]);
}

void rescue(Party& party, std::string& notice) {
    for (int i = 0; i < static_cast<int>(party.size()); ++i) {
        if (party[i].hp() == 0) {
            party[i].setHp(1);
            notice += std::string(" · ") + label(i) + " 获救，生命 0 -> 1";
        }
    }
}

ItemIds offerRelics(const Party& party, std::size_t limit, Rng& rng) {
    ItemIds pool;
    for (const auto& id : allRelicIds()) {
        if (std::none_of(party.begin(), party.end(),
                         [&](const RunState& run) { return run.hasRelic(id); }))
            pool.push_back(id);
    }
    std::shuffle(pool.begin(), pool.end(), rng.engine());
    if (pool.size() > limit)
        pool.resize(limit);
    return pool;
}

bool awardTreasure(Party& party, const TreasureRoom& room, Rng& draws, std::string& notice) {
    auto next = party;
    auto trial = draws;
    const auto& picks = room.picks.bySeat;
    int winners[] = {*picks[0], picks[1].value_or(-1)};
    std::string result;
    if (party.size() == 2 && winners[0] == winners[1]) {
        const int winner = trial.nextInt(0, 1);
        winners[1 - winner] = room.pool.size() == 2 ? 1 - winners[winner] : -1;
        result = std::string("猜拳 ") + label(winner) + " 胜    ";
    }
    for (int i = 0; i < static_cast<int>(next.size()); ++i) {
        const int index = winners[i];
        if (index != -1 && (!inPool(room.pool, index) || !next[i].addRelic(room.pool[index])))
            return false;
        result += (next.size() == 1 ? "获得遗物 " : std::string(label(i)) + " ") +
                  (index >= 0 ? relicName(room.pool[index]) : "没有剩余遗物") + "    ";
    }
    party = std::move(next);
    draws = std::move(trial);
    notice = std::move(result);
    return true;
}

bool awardCards(Party& party, const CardRoom& room, bool elite, RewardRngs& rewards,
                std::string& notice) {
    auto next = party;
    auto trial = rewards;
    std::string result;
    for (int i = 0; i < static_cast<int>(next.size()); ++i) {
        const int index = *room.picks.bySeat[i];
        if (next.size() == 2)
            result += std::string(i == 0 ? "" : "    ") + label(i) + " ";
        else if (index != -1)
            result += "已加入牌组 · ";
        if (index == -1) {
            result += "跳过选牌";
        } else {
            const auto& pool = room.offers[i];
            if (!inPool(pool, index) || !next[i].addCard(pool[index]))
                return false;
            result += CardLibrary::info(pool[index])->name;
        }

        // 双人精英奖励先洗全池再跳过已持有项，保持既有种子的抽取顺序。
        if (elite && party.size() == 2) {
            auto pool = allRelicIds();
            std::shuffle(pool.begin(), pool.end(), trial[i].engine());
            for (const auto& id : pool) {
                if (next[i].hasRelic(id))
                    continue;
                if (!next[i].addRelic(id))
                    return false;
                result += " + " + relicName(id);
                break;
            }
        }
    }
    party = std::move(next);
    rewards = std::move(trial);
    notice = std::move(result);
    return true;
}

}  // namespace sbire::rooms
