#include "run/GameSession.h"

#include <algorithm>
#include <random>

#include "core/BattleEngine.h"
#include "data/CardLibrary.h"
#include "data/RelicLibrary.h"
#include "run/BattleBuilder.h"

namespace sbire {
namespace {

const ItemIds kEmpty;
using Result = CommandResult;

int indexOf(const ItemIds& pool, const std::string& id) {
    const auto it = std::find(pool.begin(), pool.end(), id);
    return it == pool.end() ? -1 : static_cast<int>(it - pool.begin());
}

}  // namespace

GameSession::GameSession(CharacterId character, std::uint32_t seed, RelicOffer offer)
    : party_(1),
      map_(RunMap::generate(seed)),
      offer_(offer),
      encounters_(seed),
      draws_(seed ^ 0xcafe45u),
      rewards_{Rng(seed ^ 0x12b3u), Rng(seed ^ 0x45c6u)} {
    party_[0].startNewRun(character);
}

GameSession::GameSession(CharacterId first, CharacterId second, std::uint32_t seed)
    : GameSession(first, seed, RelicOffer::ChooseFromTwo) {
    party_.emplace_back().startNewRun(second);
    map_.enter(map_.startNodeId());
    notice_ = "两人各选一个相邻节点，分票时随机采用一票";
}

GameSession::~GameSession() = default;

void GameSession::startNewRun(CharacterId character, std::uint32_t seed) {
    const auto actual = seed ? seed : static_cast<std::uint32_t>(std::random_device{}());
    party_.resize(1);
    party_[0].startNewRun(character);
    encounters_ = Rng(actual);
    map_ = RunMap::generate(actual);
    lastBattle_.reset();
    encounter_ = {};
    room_ = MapRoom{};
    notice_.clear();
    events_.clear();
}

RunPhase GameSession::phase() const {
    return std::visit([](const auto& room) { return room.phase; }, room_);
}

NodeType GameSession::currentNodeType() const {
    const int id = map_.currentNode();
    return id < 0 ? NodeType::Start : map_.node(id).type;
}

std::optional<int> GameSession::selection(int seat) const {
    if (const auto* map = std::get_if<MapRoom>(&room_))
        return map->votes.bySeat.at(seat);
    if (const auto* rest = std::get_if<RestRoom>(&room_))
        return rest->targets.bySeat.at(seat);
    if (const auto* cards = std::get_if<CardRoom>(&room_))
        return cards->picks.bySeat.at(seat);
    if (const auto* chest = std::get_if<TreasureRoom>(&room_))
        return chest->picks.bySeat.at(seat);
    return std::nullopt;
}

const ItemIds& GameSession::cardRewards(int seat) const {
    const auto* cards = std::get_if<CardRoom>(&room_);
    return cards ? cards->offers.at(seat) : kEmpty;
}

const ItemIds& GameSession::relicRewards() const {
    if (const auto* cards = std::get_if<CardRoom>(&room_))
        return cards->eliteRelics;
    if (const auto* chest = std::get_if<TreasureRoom>(&room_))
        return chest->pool;
    if (const auto* relic = std::get_if<RelicRoom>(&room_))
        return relic->pool;
    return kEmpty;
}

int GameSession::restHealAmount(int seat) const {
    return phase() == RunPhase::Rest ? run(seat).restHealAmount() : 0;
}

bool GameSession::claimCard(const std::string& id) {
    return submit(0, ChooseCard{indexOf(cardRewards(), id)}).ok;
}

bool GameSession::claimRelic(const std::string& id) {
    return submit(0, ChooseRelic{indexOf(relicRewards(), id)}).ok;
}

CommandResult GameSession::submit(int seat, const GameAction& action) {
    if (seat < 0 || seat >= playerCount())
        return Result::fail("席位无效");
    if (phase() == RunPhase::Battle)
        return fight(seat, action);
    const auto result = submitRoom(seat, action);
    if (result.ok)
        events_.clear();
    return result;
}

CommandResult GameSession::submitRoom(int seat, const GameAction& action) {
    if (selection(seat))
        return Result::fail("本次选择已经确认");

    if (auto* map = std::get_if<MapRoom>(&room_)) {
        if (const auto* vote = std::get_if<ChooseNode>(&action)) {
            if (!map_.canEnter(vote->node))
                return Result::fail("该节点不可达");
            return choose(seat, map->votes, vote->node);
        }
    } else if (auto* rest = std::get_if<RestRoom>(&room_)) {
        if (std::holds_alternative<LeaveRoom>(action))
            return choose(seat, rest->targets, -1);
        if (const auto* heal = std::get_if<Rest>(&action)) {
            if (heal->target < 0 || heal->target >= playerCount())
                return Result::fail("无效的休息目标");
            return choose(seat, rest->targets, heal->target);
        }
    } else if (auto* cards = std::get_if<CardRoom>(&room_)) {
        if (std::holds_alternative<SkipCard>(action))
            return choose(seat, cards->picks, -1);
        if (const auto* card = std::get_if<ChooseCard>(&action)) {
            if (card->index < 0 || card->index >= static_cast<int>(cardRewards(seat).size()))
                return Result::fail("无效的奖励");
            return choose(seat, cards->picks, card->index);
        }
    } else if (phase() == RunPhase::Treasure || phase() == RunPhase::RelicReward) {
        auto* chest = std::get_if<TreasureRoom>(&room_);
        if (chest && !cooperative() && std::holds_alternative<LeaveRoom>(action)) {
            notice_ = "已离开宝箱";
            room_ = MapRoom{};
            return Result::success();
        }
        if (const auto* pick = std::get_if<ChooseRelic>(&action)) {
            if (pick->index < 0 || pick->index >= static_cast<int>(relicRewards().size()))
                return Result::fail("无效的遗物");
            if (chest)
                return choose(seat, chest->picks, pick->index);
            const auto& relic = relicRewards()[pick->index];
            if (!party_[seat].addRelic(relic))
                return Result::fail("无法获得遗物");
            notice_ += " · 精英奖励 " + relicName(relic);
            room_ = MapRoom{};
            return Result::success();
        }
    }
    return Result::fail("此时不能执行这个操作");
}

// 收齐前只保存选择。最后一人提交失败时，其他人已确认的选择仍然有效。
CommandResult GameSession::choose(int seat, Picks& picks, int value) {
    auto pending = picks;
    pending.bySeat[seat] = value;
    if (!pending.complete(playerCount())) {
        picks = pending;
        return Result::success();
    }
    if (phase() == RunPhase::Map)
        return enterVotedNode(pending);

    picks = pending;
    if (auto* cards = std::get_if<CardRoom>(&room_)) {
        if (!rooms::awardCards(party_, *cards, encounter_.elite, rewards_, notice_)) {
            picks.bySeat[seat].reset();
            return Result::fail("发放奖励失败");
        }
        if (!cards->eliteRelics.empty()) {
            room_ = RelicRoom{std::move(cards->eliteRelics)};
            return Result::success();
        }
    } else if (auto* chest = std::get_if<TreasureRoom>(&room_)) {
        if (!rooms::awardTreasure(party_, *chest, draws_, notice_)) {
            picks.bySeat[seat].reset();
            return Result::fail("分配遗物失败");
        }
    } else {
        rooms::rest(party_, pending, notice_);
    }
    room_ = MapRoom{};
    return Result::success();
}

// 先准备房间。只有组装成功后才移动、消耗随机数并释放上一场战斗。
CommandResult GameSession::enterVotedNode(const Picks& votes) {
    auto draws = draws_;
    std::string notice;
    const int id = rooms::resolveVote(votes, draws, notice);
    const auto& node = map_.node(id);
    RoomState next = MapRoom{};
    Encounter encounter;
    switch (node.type) {
        case NodeType::Start:
            break;
        case NodeType::Rest:
            next = RestRoom{};
            break;
        case NodeType::Treasure: {
            auto pool =
                rooms::offerRelics(party_, relicLimit(), cooperative() ? draws : encounters_);
            if (cooperative() && pool.empty())
                notice += " · 队伍已集齐遗物，空箱已通过";
            else
                next = TreasureRoom{{}, std::move(pool)};
            break;
        }
        case NodeType::Battle:
        case NodeType::Elite:
        case NodeType::Boss: {
            auto trial = encounters_;
            encounter = rollEncounter(node.type, node.row, trial);
            auto engine = createBattle(run(), encounter, trial.nextInt(1, 1000000),
                                       cooperative() ? &run(1) : nullptr);
            if (!engine)
                return Result::fail("遭遇构建失败，请重新确认");
            encounters_ = std::move(trial);
            next = BattleRoom{std::move(engine)};
            break;
        }
    }
    map_.enter(id);
    room_ = std::move(next);
    lastBattle_.reset();
    encounter_ = std::move(encounter);
    draws_ = std::move(draws);
    notice_ = std::move(notice);
    return Result::success();
}

bool GameSession::hasBattle() const {
    return phase() == RunPhase::Battle || lastBattle_ != nullptr;
}

BattleEngine& GameSession::activeBattle() {
    return *std::get<BattleRoom>(room_).engine;
}

const BattleEngine& GameSession::battle() const {
    if (lastBattle_)
        return *lastBattle_;
    return *std::get<BattleRoom>(room_).engine;
}

CommandResult GameSession::fight(int seat, const GameAction& action) {
    if (const auto* play = std::get_if<PlayCard>(&action)) {
        const auto& deck = activeBattle().state().participant(seat).deck;
        const int index = deck.handIndex(seat, play->token);
        if (index < 0)
            return Result::fail("这张牌已不在你的手中");
        return afterStep(activeBattle().playCard(seat, index, play->targetId));
    }
    if (std::holds_alternative<EndTurn>(action) || std::holds_alternative<ResumeTurn>(action))
        return afterStep(activeBattle().setEnded(seat, std::holds_alternative<EndTurn>(action)));
    return Result::fail("请选择战斗操作");
}

CommandResult GameSession::afterStep(CommandResult result) {
    if (!result.ok)
        return result;
    events_ = activeBattle().events();
    if (activeBattle().finished() && !settleBattle())
        return Result::fail("战果写回失败");
    return result;
}

bool GameSession::settleBattle() {
    if (phase() != RunPhase::Battle || !activeBattle().finished())
        return false;
    const auto& state = activeBattle().state();
    auto next = party_;
    for (int i = 0; i < playerCount(); ++i) {
        if (!next[i].settleBattle(map_.currentNode(), state, i))
            return false;
    }
    party_ = std::move(next);
    lastBattle_ = std::move(std::get<BattleRoom>(room_).engine);
    notice_ = "第 " + std::to_string(state.turn()) + " 轮 · ";
    if (state.phase() == BattlePhase::Defeat) {
        notice_ += cooperative() ? "队伍战败" : "战败";
        room_ = DefeatRoom{};
    } else if (encounter_.boss) {
        notice_ += cooperative() ? "两人共同击败了首领" : "击败了首领";
        room_ = VictoryRoom{};
    } else {
        notice_ += cooperative() ? "队伍获胜" : "获胜";
        rooms::rescue(party_, notice_);
        CardRoom cards;
        for (int i = 0; i < playerCount(); ++i) {
            auto& rng = cooperative() ? rewards_[i] : encounters_;
            cards.offers[i] = CardLibrary::rewardChoices(rng, run(i).character(), 3);
        }
        if (encounter_.elite && !cooperative())
            cards.eliteRelics = rooms::offerRelics(party_, relicLimit(), encounters_);
        room_ = std::move(cards);
    }
    return true;
}

}  // namespace sbire
