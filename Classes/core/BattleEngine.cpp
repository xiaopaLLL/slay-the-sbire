// =============================================================================
// 文件：Classes/core/BattleEngine.cpp
// 职责：单场战斗规则引擎实现。
// 说明：负责出牌校验、待结算队列、回合推进、遗物触发、敌人意图和胜负判定。
// 调用关系：单机控制台、图形场景和双人房主会话使用同一套规则修改 BattleState。
// =============================================================================

#include "core/BattleEngine.h"

#include <string>
#include <utility>

namespace sbire {

// 空敌人列表会原样返回，已有战斗也不会被重置。新引擎须成功开战后才能读取 state()。
void BattleEngine::start(BattleSetup setup) {
    if (setup.enemies.empty()) {
        return;
    }

    std::string names;
    for (const auto& enemy : setup.enemies) {
        if (!enemy) {
            continue;
        }
        if (!names.empty()) {
            names += "、";
        }
        names += enemy->name();
    }

    state_ = std::make_unique<BattleState>(std::move(static_cast<PlayerSetup&>(setup)),
                                           std::move(setup.teammate), std::move(setup.enemies));
    playQueue_.reset();
    pendingEndTurn_ = false;
    started_ = true;

    state_->setPhase(BattlePhase::PlayerTurn);
    state_->addLog("战斗开始：遭遇 " + names);
    for (int seat = 0; seat < state_->playerCount(); ++seat) {
        auto& p = state_->participant(seat);
        p.deck.shuffle(p.rng);
        triggerRelics(p, RelicTrigger::BattleStart);
    }
    beginPlayerTurn();
    refreshEnemyIntents();
}

void BattleEngine::beginPlayerTurn() {
    state_->addLog("第 " + std::to_string(state_->turn()) + " 回合开始");
    for (int seat = 0; seat < state_->playerCount(); ++seat) {
        auto& p = state_->participant(seat);
        if (!p.actor.alive()) continue;
        p.ended = false;
        p.cardsPlayed = 0;
        // 首轮不清开战遗物给的盾。
        if (state_->turn() > 1) {
            const int kept = p.character == CharacterId::LanternKeeper ? p.actor.block() / 2 : 0;
            p.actor.setBlock(kept);
            if (kept > 0) state_->logFor(p, "守灯：保留 " + std::to_string(kept) + " 点护盾");
        }
        p.energy = kEnergyPerTurn;
        const int drawn = p.deck.draw(kCardsPerTurn, p.rng);
        state_->logFor(p, "抽 " + std::to_string(drawn) + " 张牌，能量恢复为 " +
                           std::to_string(kEnergyPerTurn));
    }
}

CommandResult BattleEngine::playCard(int handIndex, const std::string& targetId) {
    if (started() && state_->cooperative()) return CommandResult::fail("请指定出牌玩家");
    return enqueue(0, handIndex, targetId);
}

CommandResult BattleEngine::playTeamCard(int seat, int handIndex, const std::string& targetId) {
    if (!started() || !state_->cooperative() || hasPendingWork()) {
        return CommandResult::fail("当前不可出牌");
    }
    const auto accepted = enqueue(seat, handIndex, targetId);
    if (accepted.ok) resolveNextCard();
    return accepted;
}

CommandResult BattleEngine::enqueue(int seat, int handIndex, const std::string& targetId) {
    if (!started() || state_->phase() != BattlePhase::PlayerTurn) {
        return CommandResult::fail("当前不是玩家回合");
    }
    if (pendingEndTurn_) return CommandResult::fail("已请求结束回合，等待队列结算");
    if (seat < 0 || seat >= state_->playerCount()) return CommandResult::fail("座位无效");
    auto& player = state_->participant(seat);
    if (!player.actor.alive() || player.ended) return CommandResult::fail("当前不能行动");
    if (handIndex < 0 || handIndex >= player.deck.handSize()) {
        return CommandResult::fail("手牌序号无效");
    }
    const auto& card = player.deck.hand()[handIndex];
    if (!card) return CommandResult::fail("手牌为空");
    if (!card->affordable(player.energy)) {
        return CommandResult::fail("能量不足（需要 " + std::to_string(card->cost()) + " 点）");
    }
    if (card->target() == TargetType::Enemy) {
        const auto* target = state_->enemy(targetId);
        if (!target || !target->alive()) {
            return CommandResult::fail(state_->cooperative() ? "目标已倒下，请重新选择" : "目标无效");
        }
    } else if (state_->cooperative() && !targetId.empty()) {
        return CommandResult::fail("自身牌不能指定其他目标");
    }

    auto taken = player.deck.takeFromHand(handIndex);
    player.energy -= taken->cost();
    playQueue_.enqueueBack(taken, player.actor.id(), targetId);
    if (!state_->cooperative()) {
        state_->addLog("入队：「" + taken->name() + "」（待结算 " +
                       std::to_string(playQueue_.size()) + " 张）");
    }
    return CommandResult::success();
}

// 一次只结算队首的一张牌，或在队列已空时处理一次结束回合请求。
CardPlayStepResult BattleEngine::resolveNextCard() {
    CardPlayStepResult step;// step本身保存了本次结算的结果，包括是否结算了一张牌、结算的卡牌、传给牌效的目标 ID、是否执行了结束回合请求、战斗是否结束以及被取消的待结算记录数。
    if (!started_ || !state_) {
        return step;
    }

    if (finished()) {
        step.cancelledCount = cancelPendingPlays("战斗已结束");
        pendingEndTurn_ = false;
        step.battleEnded = true;
        return step;
    }

    if (!playQueue_.empty()) {
        CardPlayEntry entry;
        playQueue_.popFront(entry);// playQueue_维护了CardPlayEntry的队列，popFront将队首的CardPlayEntry取出并写入entry，如果队列为空则返回false，保留entry原值。
        if (!entry.card) {
            return step;
        }
        
        // 单机允许预先排入多张牌。合作请求在受理时已校验目标，立即结算，不能自动改选。
        std::string targetId = entry.targetId;
        if (!state_->cooperative() && entry.card->target() == TargetType::Enemy) {
            const Enemy* target = state_->enemy(targetId);
            if (target == nullptr || !target->alive()) {
                const auto alive = state_->aliveEnemies();
                if (!alive.empty()) {
                    targetId = alive.front()->id();
                    state_->addLog("原目标已倒下，改为以 " + alive.front()->name() + " 为目标");
                }
            }
        }

        step.resolved = true;
        step.card = entry.card;
        step.targetId = targetId;
        // 队列条目仅由 enqueue 创建。来源 ID 在一场战斗内不变。
        auto& player = *state_->owner(entry.sourceId);
        state_->logFor(player, "打出「" + entry.card->name() + "」");
        entry.card->play(*state_, entry.sourceId, targetId);
        triggerRelics(player, RelicTrigger::CardPlayed, entry.card.get(), targetId);
        player.deck.moveToDiscard(entry.card);
        ++player.cardsPlayed;
        if (player.character == CharacterId::AshDancer) {
            if (player.cardsPlayed % 3 == 0) {
                int hitCount = 0;
                for (Enemy* enemy : state_->aliveEnemies()) {
                    if (enemy == nullptr || !enemy->alive()) {
                        continue;
                    }
                    enemy->takeDamage(3);
                    ++hitCount;
                }
                if (hitCount > 0) {
                    state_->logFor(player, "连击：第 " + std::to_string(player.cardsPlayed) +
                                   " 张牌，对所有敌人造成 3 点伤害");
                }
            }
        }

        // 玩家操作可能改变敌人的判断条件，每张牌结算完立即刷新意图，保证“看到的就是要执行的”。
        refreshEnemyIntents(&player);
        checkBattleEnd();//这一步对state的phase_进行修改，可能会把phase_改为Victory或者Defeat
        step.battleEnded = finished();//finished()会检查state的phase_是否为Victory或者Defeat，如果是则返回true，否则返回false，传回step用来告诉调用方战斗是否结束

        if (step.battleEnded) {
            step.cancelledCount = cancelPendingPlays("战斗已结束");
            pendingEndTurn_ = false;
        }
        return step;
    }

    // 队列已经清空，可以执行玩家先前提交的结束回合请求。
    if (pendingEndTurn_ && state_->phase() == BattlePhase::PlayerTurn) {
        pendingEndTurn_ = false;
        executeEndTurnNow();
        step.endTurnExecuted = true;
        step.battleEnded = finished();
        return step;
    }

    return step;
}

// 连续调用单步结算，累计实际结算的牌数，遇到无法继续推进的步骤就退出。
int BattleEngine::flushPlayQueue() {
    int resolvedCount = 0;
    while (started_ && hasPendingWork()) {
        const auto step = resolveNextCard();
        if (step.resolved) {
            ++resolvedCount;
        }
        if (!step.resolved && !step.endTurnExecuted && step.cancelledCount == 0) {
            break;
        }
    }
    return resolvedCount;
}

// 个人等待不会驱动队列。最后一个存活者点结束后，在本次调用中锁定预告并收尾。
CommandResult BattleEngine::setEnded(int seat, bool ended) {
    if (!started() || !state_->cooperative() || state_->phase() != BattlePhase::PlayerTurn ||
        seat < 0 || seat >= state_->playerCount() || hasPendingWork()) {
        return CommandResult::fail("当前不可更改结束状态");
    }
    auto& p = state_->participant(seat);
    if (!p.actor.alive()) return CommandResult::fail("已倒下，等待队友");
    if (p.ended == ended) return CommandResult::fail("结束状态未变化");
    p.ended = ended;
    state_->logFor(p, ended ? "结束行动" : "继续行动");
    for (int i = 0; i < state_->playerCount(); ++i) {
        const auto& other = state_->participant(i);
        if (other.actor.alive() && !other.ended) return CommandResult::success();
    }
    executeEndTurnNow();
    return CommandResult::success();
}

// 受理结束回合请求，队列中的牌优先结算。
CommandResult BattleEngine::endTurn() {
    if (started() && state_->cooperative()) return CommandResult::fail("请指定结束行动的玩家");
    if (!started_ || state_->phase() != BattlePhase::PlayerTurn) {
        return CommandResult::fail("当前不是玩家回合");
    }

    if (pendingEndTurn_) {
        return CommandResult::fail("已请求结束回合，等待队列结算");
    }

    if (!playQueue_.empty()) {
        pendingEndTurn_ = true;  // 先登记请求，留给队列清空后的下一步执行。
        state_->addLog("已排队：待 " + std::to_string(playQueue_.size()) +
                       " 张牌结算后结束回合");
        return CommandResult::success();
    }

    executeEndTurnNow();//这一步会进一步结算回合以及开始敌方回合
    return CommandResult::success();
}

// 弃置余下的手牌、结算回合结束遗物和玩家中毒，再按战况决定是否进入敌方行动。
void BattleEngine::executeEndTurnNow() {
    state_->setPhase(BattlePhase::EnemyTurn);
    for (int i = 0; i < state_->playerCount(); ++i) {
        auto& p = state_->participant(i);
        if (!p.actor.alive()) continue;
        const int discarded = p.deck.discardHand();
        state_->logFor(p, "结束回合，弃置 " + std::to_string(discarded) + " 张手牌");
        triggerRelics(p, RelicTrigger::TurnEnd);
        if (p.actor.status(StatusType::Poison) > 0) {
            const int before = p.actor.hp();
            p.actor.tickPoison();
            state_->logFor(p, "中毒发作：失去 " + std::to_string(before - p.actor.hp()) +
                " 点生命（无视护盾），剩余 " + std::to_string(p.actor.status(StatusType::Poison)) +
                " 层");
        }
    }
    checkBattleEnd();
    if (state_->phase() == BattlePhase::Defeat) {
        return;
    }

    beginEnemyTurn();
}

// 先统一结算敌方中毒，再让存活敌人依序行动，战斗继续时切换到下一回合。
void BattleEngine::beginEnemyTurn() {
    state_->addLog("敌方回合");
    // 先统一结算敌方中毒。
    for (auto& enemy : state_->enemies()) {
        if (!enemy || !enemy->alive()) {
            continue;
        }
        const int poison = enemy->status(StatusType::Poison);
        if (poison <= 0) {
            continue;
        }
        const int hpBefore = enemy->hp();
        enemy->tickPoison();
        const int lost = hpBefore - enemy->hp();
        state_->addLog(enemy->name() + " 中毒发作：失去 " + std::to_string(lost) +
                       " 点生命（无视护盾），剩余 " +
                       std::to_string(enemy->status(StatusType::Poison)) + " 层");
    }

    // 再按数组顺序行动；已经倒下的敌人跳过。
    for (auto& enemy : state_->enemies()) {
        if (!enemy || !enemy->alive()) {
            continue;
        }
        enemy->clearBlock();  // 敌人上一回合的护盾只保护玩家回合
        executeEnemyIntent(*enemy);
        checkBattleEnd();
        if (state_->phase() == BattlePhase::Defeat) {
            return;
        }
    }

    checkBattleEnd();
    if (state_->phase() != BattlePhase::EnemyTurn) {
        return;
    }

    state_->nextTurn();
    state_->setPhase(BattlePhase::PlayerTurn);
    beginPlayerTurn();
    refreshEnemyIntents();
}

// 执行指定敌人已经规划好的动作，随后推进它的意图序号。
void BattleEngine::executeEnemyIntent(Enemy& enemy) {
    const Intent intent = enemy.intent();
    const int strength = enemy.status(StatusType::Strength);

    switch (intent.kind) {
        case IntentKind::Attack:
        case IntentKind::AttackDefend: {
            const int damage = intent.damage + strength;
            const bool alsoBlock = intent.kind == IntentKind::AttackDefend;
            for (int hit = 0; hit < intent.hits; ++hit) {
                for (int seat = 0; seat < state_->playerCount(); ++seat) {
                    auto& p = state_->participant(seat);
                    if (!p.actor.alive() && state_->cooperative()) continue;
                    const int dealt = p.actor.takeDamage(damage);
                    std::string line = enemy.name() + " 使用「" + intent.label + "」，造成 " +
                                       std::to_string(dealt) + " 点伤害";
                    if (alsoBlock && !state_->cooperative()) {
                        line += "并获得 " + std::to_string(intent.block) + " 点护盾";
                    }
                    state_->logFor(p, line);
                }
            }
            if (alsoBlock) {
                enemy.gainBlock(intent.block);
                if (state_->cooperative()) {
                    state_->addLog(enemy.name() + " 获得 " + std::to_string(intent.block) + " 点护盾");
                }
            }
            break;
        }
        case IntentKind::Defend: {
            enemy.gainBlock(intent.block);
            state_->addLog(enemy.name() + " 获得 " + std::to_string(intent.block) + " 点护盾");
            break;
        }
        case IntentKind::Buff: {
            enemy.addStatus(StatusType::Strength, intent.strength);
            state_->addLog(enemy.name() + " 的力量 +" + std::to_string(intent.strength));
            break;
        }
        case IntentKind::Debuff: {
            for (int seat = 0; seat < state_->playerCount(); ++seat) {
                auto& p = state_->participant(seat);
                if (!p.actor.alive()) continue;
                p.actor.addStatus(StatusType::Poison, intent.poison);
                state_->logFor(p, enemy.name() + " 施加了 " + std::to_string(intent.poison) + " 层中毒");
            }
            break;
        }
        case IntentKind::Heal: {
            const int healed = enemy.heal(intent.heal);
            if (intent.block > 0) {
                enemy.gainBlock(intent.block);
            }
            state_->addLog(enemy.name() + " 恢复 " + std::to_string(healed) + " 点生命" +
                           (intent.block > 0 ? "并获得 " + std::to_string(intent.block) + " 点护盾"
                                             : ""));
            break;
        }
        case IntentKind::Unknown:
            break;
    }

    enemy.advanceIntent();
}

// 根据最新战况让存活敌人重新规划意图。
void BattleEngine::refreshEnemyIntents(const BattlePlayer* source) {
    if (!state_) {
        return;
    }
    for (auto& enemy : state_->enemies()) {
        if (enemy && enemy->alive()) {
            const Intent before = enemy->intent();
            enemy->planIntent(*state_);
            const auto& now = enemy->intent();
            if (source && state_->cooperative() &&
                (before.label != now.label || before.damage != now.damage || before.poison != now.poison)) {
                state_->logFor(*source, enemy->name() + " 改用「" + now.label + "」" +
                                         now.describe(enemy->status(StatusType::Strength)));
            }
        }
    }
}

// switch 看的是引擎传入的事件。每件遗物都收到对应回调，未重写时执行基类空实现。
// Relic::trigger() 只提供标记，在这里不参与筛选。
void BattleEngine::triggerRelics(BattlePlayer& owner, RelicTrigger trigger, const Card* card,
                                 const std::string& targetId) {
    for (auto& relic : owner.relics) {
        if (!relic) {
            continue;
        }
        switch (trigger) {
            case RelicTrigger::BattleStart:
                relic->onBattleStart(*state_, owner);
                break;
            case RelicTrigger::CardPlayed:
                if (card != nullptr) {
                    relic->onCardPlayed(*state_, owner, *card, targetId);
                }
                break;
            case RelicTrigger::TurnEnd:
                relic->onTurnEnd(*state_, owner);
                break;
            case RelicTrigger::Passive:
                break;
        }
    }
}

// 清空待结算队列，把取出的卡牌送入弃牌堆并记录取消原因。
int BattleEngine::cancelPendingPlays(const std::string& reasonLog) {
    auto removed = playQueue_.clear();
    for (auto& entry : removed) {
        if (entry.card) {
            state_->owner(entry.sourceId)->deck.moveToDiscard(entry.card);
        }
    }
    if (!removed.empty()) {
        state_->addLog(reasonLog + "，取消剩余 " + std::to_string(removed.size()) +
                       " 张待结算卡牌");
    }
    return static_cast<int>(removed.size());
}

// 先检查敌人是否全部倒下，再检查玩家是否倒下，必要时写入结束阶段。
void BattleEngine::checkBattleEnd() {
    if (state_->phase() == BattlePhase::Victory || state_->phase() == BattlePhase::Defeat) {
        return;
    }

    if (state_->allEnemiesDead()) {
        state_->setPhase(BattlePhase::Victory);
        state_->addLog("战斗胜利");
    } else if (state_->teamDefeated()) {
        state_->setPhase(BattlePhase::Defeat);
        state_->addLog("战斗失败");
    }
}

// 报告队列当前状态，等待结束回合的请求优先于待结算牌。
CardPlayQueueState BattleEngine::queueState() const {
    if (!started_ || !state_) {
        return CardPlayQueueState::Idle;
    }
    if (pendingEndTurn_) {
        return CardPlayQueueState::PendingEndTurn;
    }
    if (!playQueue_.empty()) {
        return CardPlayQueueState::Resolving;
    }
    return CardPlayQueueState::Idle;
}

// 判断已经开战的战斗是否进入胜利或失败阶段。
bool BattleEngine::finished() const {
    if (!started_ || !state_) {
        return false;
    }
    return state_->phase() == BattlePhase::Victory || state_->phase() == BattlePhase::Defeat;
}

}  // namespace sbire
