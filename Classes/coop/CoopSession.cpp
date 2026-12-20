#include "coop/CoopSession.h"

#include <algorithm>
#include <utility>

#include "data/CardLibrary.h"
#include "data/CharacterLibrary.h"
#include "data/RelicLibrary.h"
#include "run/BattleBuilder.h"

namespace sbire::coop {
namespace {

const char* label(int seat) {
    return seat == 0 ? "甲" : "乙";
}

bool sameRequest(const Command& a, const Command& b) {
    return a.room == b.room && a.step == b.step && a.turn == b.turn && a.number == b.number &&
           a.action.op == b.action.op && a.action.value == b.action.value &&
           a.action.target == b.action.target;
}

int tokenAt(const Deck& deck, int seat, int index) {
    return deck.entryAt(index) * kSeats + seat;
}

std::string describeIntent(const Enemy& enemy) {
    if (!enemy.alive())
        return "已击倒";
    const auto& intent = enemy.intent();
    const int strength = enemy.status(StatusType::Strength);
    if (intent.kind == IntentKind::Attack) {
        const auto hits = intent.hits > 1 ? " × " + std::to_string(intent.hits) : std::string{};
        return "每人 " + std::to_string(intent.damage + strength) + hits;
    }
    if (intent.kind == IntentKind::AttackDefend) {
        return "每人 " + std::to_string(intent.damage + strength) + " / 自盾 " +
               std::to_string(intent.block);
    }
    if (intent.kind == IntentKind::Debuff)
        return "每人中毒 " + std::to_string(intent.poison);
    return intent.describe(strength);
}

}  // namespace

CoopSession::CoopSession(std::string hostName, int room, std::uint32_t seed)
    : room_(room),
      map_(RunMap::generate(seed)),
      encounters_(seed),
      draws_(seed ^ 0xcafe45u),
      rewards_{Rng(seed ^ 0x12b3u), Rng(seed ^ 0x45c6u)} {
    names_[0] = std::move(hostName);
}

bool CoopSession::join(std::string guestName) {
    if (stage_ != Stage::Lobby || !names_[1].empty() || guestName.empty())
        return false;
    names_[1] = std::move(guestName);
    ++revision_;
    return true;
}

void CoopSession::leaveLobby() {
    if (stage_ != Stage::Lobby)
        return;
    names_[1].clear();
    roles_[1] = -1;
    last_[1] = {};
    lastHover_[1] = 0;
    enter(Stage::Lobby);
    ++revision_;
}

void CoopSession::enter(Stage stage) {
    stage_ = stage;
    ++step_;
    ready_ = {};
    preview_ = {};
    selected_ = {};
}

CommandResult CoopSession::submit(int seat, const Command& cmd) {
    if (seat < 0 || seat >= kSeats || names_[seat].empty() || cmd.room != room_ ||
        cmd.number <= 0) {
        return CommandResult::fail("房间或玩家无效");
    }
    const bool preview = cmd.action.op == Op::Hover;
    auto& last = last_[seat];
    // 同时只允许本人一个未确认动作。旧号不能重放，同号换牌也不能通过。
    if (!preview && cmd.number <= last.command.number) {
        if (sameRequest(last.command, cmd))
            return last.result;
        return CommandResult::fail("重复或过期的操作");
    }
    const int turn = stage_ == Stage::Battle ? battle_->state().turn() : 0;
    if (cmd.step != step_ || cmd.turn != turn || terminal(stage_)) {
        return CommandResult::fail("该步骤或回合已经结束");
    }
    if (preview) {
        if (cmd.number <= lastHover_[seat])
            return CommandResult::fail("过期的预览");
        lastHover_[seat] = cmd.number;
        return hover(seat, cmd.action.value);
    }

    const auto result = handle(seat, cmd.action);
    last = {cmd, result};
    if (result.ok) {
        ++revision_;
        if (cmd.action.op != Op::Play) {
            playedCard_.clear();
            actor_ = target_ = -1;
        }
    }
    return result;
}

CommandResult CoopSession::handle(int seat, Action action) {
    const int value = action.value;
    switch (stage_) {
        case Stage::Lobby:
            if (action.op == Op::Select && (value == 0 || value == 1)) {
                roles_[seat] = value;
                ready_[seat] = false;
                return CommandResult::success();
            }
            if (action.op == Op::Ready && (value == 0 || value == 1)) {
                if (roles_[seat] < 0)
                    return CommandResult::fail("请先选角色");
                ready_[seat] = value == 1;
                return CommandResult::success();
            }
            if (action.op == Op::Start && seat == 0) {
                if (!ready_[0] || !ready_[1])
                    return CommandResult::fail("等待双方准备");
                for (int i = 0; i < kSeats; ++i) {
                    runs_[i].startNewRun(static_cast<CharacterId>(roles_[i]));
                }
                map_.enter(map_.startNodeId());
                route_.push_back(map_.currentNode());
                notice_ = "两人各选一个相邻节点，分票时随机采用一票";
                enter(Stage::Map);
                return CommandResult::success();
            }
            break;
        case Stage::Loading:
            if (action.op == Op::Loaded && !ready_[seat]) {
                ready_[seat] = true;
                if (ready_[0] && ready_[1])
                    enter(Stage::Battle);
                return CommandResult::success();
            }
            break;
        case Stage::Battle:
            return play(seat, action);
        case Stage::Map:
            if (action.op == Op::Vote)
                return choose(seat, value);
            break;
        case Stage::Reward:
        case Stage::Treasure:
        case Stage::Rest:
            if (action.op == Op::Choose)
                return choose(seat, value);
            break;
        default:
            break;
    }
    return CommandResult::fail("此时不能执行这个操作");
}

CommandResult CoopSession::choose(int seat, int value) {
    if (ready_[seat])
        return CommandResult::fail("本次选择已经确认");
    if (stage_ == Stage::Map) {
        if (!map_.canEnter(value))
            return CommandResult::fail("该节点不可达");
    } else if (stage_ == Stage::Rest) {
        if (value < -1 || value >= kSeats)
            return CommandResult::fail("无效的休息目标");
    } else if (value < (stage_ == Stage::Reward ? -1 : 0) ||
               value >= static_cast<int>(choices_[seat].size())) {
        return CommandResult::fail("无效的奖励");
    }
    selected_[seat] = value;
    ready_[seat] = true;
    if (!ready_[1 - seat])
        return CommandResult::success();
    if (stage_ == Stage::Map) {
        auto result = enterNode();
        if (!result.ok) {
            ready_[seat] = false;
            selected_[seat].reset();
        }
        return result;
    }
    if (stage_ == Stage::Reward)
        awardCards();
    if (stage_ == Stage::Treasure)
        awardTreasure();
    if (stage_ == Stage::Rest)
        rest();
    finishRoom();
    return CommandResult::success();
}

CommandResult CoopSession::enterNode() {
    Rng trialDraws = draws_;
    const int a = *selected_[0], b = *selected_[1];
    const int id = (a == b || trialDraws.nextInt(0, 1) == 0) ? a : b;
    const auto& node = map_.node(id);
    // 先尝试组装，不能因构建失败走到没有内容的节点或重抽遭遇。
    Stage next = Stage::Rest;
    if (node.type == NodeType::Treasure) {
        next = Stage::Treasure;
        auto ids = allRelicIds();
        ids.erase(std::remove_if(ids.begin(), ids.end(),
                                 [this](const std::string& item) {
                                     return runs_[0].hasRelic(item) || runs_[1].hasRelic(item);
                                 }),
                  ids.end());
        std::shuffle(ids.begin(), ids.end(), trialDraws.engine());
        if (ids.size() > kSeats)
            ids.resize(kSeats);
        choices_[0] = choices_[1] = std::move(ids);
    } else if (node.type != NodeType::Rest) {
        Rng trial = encounters_;
        const auto encounter = rollEncounter(node.type, node.row, trial);
        auto engine = createBattle(runs_[0], encounter, trial.nextInt(1, 1000000), &runs_[1]);
        if (!engine)
            return CommandResult::fail("遭遇构建失败，请重新确认");
        battle_ = std::move(engine);
        encounter_ = encounter.name;
        encounters_ = std::move(trial);
        next = Stage::Loading;
    }
    draws_ = std::move(trialDraws);
    map_.enter(id);
    route_.push_back(id);
    notice_ = a == b ? "一致选择节点 " + std::to_string(id)
                     : "甲投 " + std::to_string(a) + "，乙投 " + std::to_string(b) + "，抽中节点 " +
                           std::to_string(id);
    enter(next);
    if (stage_ == Stage::Treasure && choices_[0].empty()) {
        notice_ += " · 队伍已集齐遗物，空箱已通过";
        finishRoom();
    }
    return CommandResult::success();
}

int CoopSession::handIndex(int seat, int token) const {
    const auto& deck = battle_->state().participant(seat).deck;
    for (int i = 0; i < deck.handSize(); ++i) {
        if (tokenAt(deck, seat, i) == token)
            return i;
    }
    return -1;
}

CommandResult CoopSession::hover(int seat, int token) {
    if (stage_ != Stage::Battle)
        return CommandResult::fail("不在战斗中");
    const auto& player = battle_->state().participant(seat);
    if (token != -1 && (!player.actor.alive() || handIndex(seat, token) < 0)) {
        return CommandResult::fail("预览牌已失效");
    }
    preview_[seat] = token;
    return CommandResult::success();
}

CommandResult CoopSession::play(int seat, Action action) {
    const auto& state = battle_->state();
    const int previousTurn = state.turn();
    CommandResult result;
    if (action.op == Op::End || action.op == Op::Resume) {
        result = battle_->setEnded(seat, action.op == Op::End);
    } else if (action.op == Op::Play) {
        const int index = handIndex(seat, action.value);
        if (index < 0)
            return CommandResult::fail("这张牌已不在你的手中");
        if (action.target < -1 || action.target >= static_cast<int>(state.enemies().size())) {
            return CommandResult::fail("请重新选择目标");
        }
        const auto& p = state.participant(seat);
        const std::string cardId = p.deck.hand()[index]->id();
        const std::string target = action.target == -1 ? "" : state.enemies()[action.target]->id();
        result = battle_->playTeamCard(seat, index, target);
        if (result.ok) {
            actor_ = seat;
            playedCard_ = cardId;
            target_ = action.target;
            if (preview_[seat] == action.value)
                preview_[seat] = 0;
        }
    } else {
        return CommandResult::fail("请选择战斗操作");
    }
    if (result.ok) {
        if (state.turn() != previousTurn)
            preview_ = {};
        if (battle_->finished())
            endBattle();
    }
    return result;
}

void CoopSession::endBattle() {
    const auto& state = battle_->state();
    const int id = map_.currentNode();
    const bool lost = state.phase() == BattlePhase::Defeat;
    const bool boss = map_.node(id).type == NodeType::Boss;
    auto next = runs_;
    for (int i = 0; i < kSeats; ++i) {
        if (!next[i].settleBattle(id, state, i))
            return;
    }
    runs_ = std::move(next);
    const auto lastTurn = "第 " + std::to_string(state.turn()) + " 轮 · ";
    if (lost || boss) {
        notice_ = lastTurn + (lost ? "队伍战败" : "两人共同击败了首领");
        enter(lost ? Stage::Defeat : Stage::Victory);
        return;
    }
    notice_ = lastTurn + "队伍获胜";
    for (int i = 0; i < kSeats; ++i) {
        if (runs_[i].hp() == 0) {
            runs_[i].setHp(1);
            notice_ += std::string(" · ") + label(i) + " 获救，生命 0 → 1";
        }
        choices_[i] = CardLibrary::rewardChoices(rewards_[i], runs_[i].character(), 3);
    }
    enter(Stage::Reward);
}

void CoopSession::awardCards() {
    const bool elite = map_.node(map_.currentNode()).type == NodeType::Elite;
    notice_.clear();
    for (int i = 0; i < kSeats; ++i) {
        const int index = *selected_[i];
        notice_ += std::string(i == 0 ? "" : "    ") + label(i) + " ";
        if (index >= 0) {
            const auto& chosen = choices_[i][index];
            runs_[i].addCard(chosen);
            notice_ += CardLibrary::create(chosen)->name();
        } else {
            notice_ += "跳过选牌";
        }
        if (!elite)
            continue;
        auto relics = allRelicIds();
        std::shuffle(relics.begin(), relics.end(), rewards_[i].engine());
        for (const auto& item : relics) {
            if (runs_[i].addRelic(item)) {
                notice_ += " + " + relicName(item);
                break;
            }
        }
    }
}

void CoopSession::awardTreasure() {
    const auto& pool = choices_[0];
    int winners[kSeats] = {*selected_[0], *selected_[1]};
    notice_.clear();
    if (winners[0] == winners[1]) {
        const int winner = draws_.nextInt(0, 1);
        winners[1 - winner] = pool.size() == 2 ? 1 - winners[winner] : -1;
        notice_ = std::string("猜拳 ") + label(winner) + " 胜    ";
    }
    for (int i = 0; i < kSeats; ++i) {
        const int index = winners[i];
        if (index >= 0)
            runs_[i].addRelic(pool[index]);
        notice_ += std::string(label(i)) + " " +
                   (index >= 0 ? relicName(pool[index]) : "没有剩余遗物") + "    ";
    }
}

void CoopSession::rest() {
    const int hp[] = {runs_[0].hp(), runs_[1].hp()};
    for (const auto& pick : selected_) {
        if (*pick < 0)
            continue;
        auto& target = runs_[*pick];
        target.heal(target.restHealAmount());
    }
    notice_ = "营火治疗    甲 +" + std::to_string(runs_[0].hp() - hp[0]) + "    乙 +" +
              std::to_string(runs_[1].hp() - hp[1]);
}

void CoopSession::finishRoom() {
    battle_.reset();
    choices_ = {};
    encounter_.clear();
    enter(Stage::Map);
}

View CoopSession::view(int seat) const {
    View v;
    v.room = room_;
    v.step = step_;
    v.revision = revision_;
    v.self = seat;
    v.node = map_.currentNode();
    v.route = route_;
    v.stage = stage_;
    v.selection = selected_.at(seat).value_or(-1);
    v.choices = choices_[seat];
    v.notice = notice_;
    v.encounter = encounter_;
    v.actor = actor_;
    v.target = target_;
    v.playedCard = playedCard_;
    if (stage_ == Stage::Map)
        v.map = map_.nodes();
    const bool fighting = stage_ == Stage::Loading || stage_ == Stage::Battle;
    for (int i = 0; i < kSeats; ++i) {
        auto& p = v.players[i];
        p.name = names_[i];
        p.role = roles_[i];
        p.ready = ready_[i];
        if (stage_ == Stage::Lobby)
            continue;
        const auto& run = runs_[i];
        p.hp = run.hp();
        p.maxHp = run.maxHp();
        p.deckSize = static_cast<int>(run.deck().size());
        p.relics = run.relics();
        p.wins = run.battlesWon();
        if (!fighting)
            continue;
        const auto& player = battle_->state().participant(i);
        p.hp = player.actor.hp();
        p.block = player.actor.block();
        p.strength = player.actor.status(StatusType::Strength);
        p.poison = player.actor.status(StatusType::Poison);
        p.energy = player.energy;
        p.played = player.cardsPlayed;
        p.ended = player.ended;
        const auto& deck = player.deck;
        p.handSize = deck.handSize();
        if (i == seat) {
            p.draw = deck.drawPileSize();
            p.discard = deck.discardPileSize();
            for (int j = 0; j < p.handSize; ++j) {
                v.hand.push_back({deck.hand()[j]->id(), tokenAt(deck, seat, j)});
            }
        } else if (preview_[i] > 0 && player.actor.alive()) {
            const int index = handIndex(i, preview_[i]);
            if (index >= 0)
                v.preview = deck.hand()[index]->id();
        }
    }
    if (battle_) {
        const auto& state = battle_->state();
        const auto& log = state.log();
        const auto count = std::min<std::size_t>(30, log.size());
        v.log.assign(log.end() - count, log.end());
        if (stage_ == Stage::Battle)
            v.turn = state.turn();
        if (fighting) {
            for (const auto& enemy : state.enemies()) {
                const auto& intent = enemy->intent();
                const bool attacks =
                    intent.kind == IntentKind::Attack || intent.kind == IntentKind::AttackDefend;
                const int incoming = attacks && enemy->alive()
                                         ? intent.totalDamage(enemy->status(StatusType::Strength))
                                         : 0;
                v.enemies.push_back({enemy->templateId(), enemy->name(), describeIntent(*enemy),
                                     intent.kind, incoming, enemy->hp(), enemy->maxHp(),
                                     enemy->block(), enemy->status(StatusType::Poison),
                                     enemy->status(StatusType::Strength)});
            }
        }
    }
    return v;
}

}  // namespace sbire::coop
