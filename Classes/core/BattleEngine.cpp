// =============================================================================
// 文件：Classes/core/BattleEngine.cpp
// 职责：单场战斗规则引擎实现。
// 说明：负责出牌校验、待结算队列、回合推进、遗物触发、敌人意图和胜负判定。
// 调用关系：被 ActRunner、GameSession、BattleScene 和测试调用；内部修改 BattleState。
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

    state_ = std::make_unique<BattleState>(
        setup.character, std::move(setup.playerName), setup.playerMaxHp, setup.playerHp,
        std::move(setup.enemies), std::move(setup.deck), std::move(setup.relics), setup.seed);
    playQueue_.reset();
    pendingEndTurn_ = false;
    started_ = true;

    state_->deck().shuffle(state_->rng());
    state_->setPhase(BattlePhase::PlayerTurn);
    state_->addLog("战斗开始：遭遇 " + names);

    // 战斗开始：先触发遗物，再让所有敌人计划第一个意图。
    triggerRelics(RelicTrigger::BattleStart);
    refreshEnemyIntents();
    beginPlayerTurn();
}

// 处理上回合留下的护盾，为当前回合补充能量和手牌。
void BattleEngine::beginPlayerTurn() {
    state_->addLog("第 " + std::to_string(state_->turn()) + " 回合开始");
    cardsPlayedThisTurn_ = 0;

    // 玩家护盾：默认清空；守灯人保留一半（向下取整）。
    // 第一回合的护盾来自“战斗开始”遗物，不参与衰减。
    if (state_->turn() > 1) {
        if (state_->character() == CharacterId::LanternKeeper) {
            const int kept = state_->player().block() / 2;
            state_->player().setBlock(kept);
            if (kept > 0) {
                state_->addLog("守灯：保留 " + std::to_string(kept) + " 点护盾");
            }
        } else {
            state_->player().clearBlock();
        }
    }

    state_->setEnergy(kEnergyPerTurn);
    const int drawn = state_->deck().draw(kCardsPerTurn, state_->rng());
    state_->addLog("抽 " + std::to_string(drawn) + " 张牌，能量恢复为 " +
                   std::to_string(kEnergyPerTurn));
}

// 校验这次出牌，成功返回时卡牌已离手、费用已扣除、牌效等待队列结算。
CommandResult BattleEngine::playCard(int handIndex, const std::string& targetId) {
    if (!started_ || state_->phase() != BattlePhase::PlayerTurn) {
        return CommandResult::fail("当前不是玩家回合");
    }

    if (pendingEndTurn_) {
        return CommandResult::fail("已请求结束回合，等待队列结算");
    }

    const auto& hand = state_->deck().hand();
    if (handIndex < 0 || handIndex >= static_cast<int>(hand.size())) {
        return CommandResult::fail("手牌序号无效");
    }

    const auto card = hand[handIndex];
    if (!card) {
        return CommandResult::fail("手牌为空");
    }

    if (card->cost() < 0 || state_->energy() < card->cost()) {
        return CommandResult::fail("能量不足（需要 " + std::to_string(card->cost()) + " 点）");
    }

    if (card->target() == TargetType::Enemy) {
        Enemy* target = state_->enemy(targetId);
        if (target == nullptr || !target->alive()) {
            return CommandResult::fail("目标无效");
        }
    }

    // 保存卡牌对象、出牌者 ID 和目标 ID，出队时直接用这条记录结算。
    auto taken = state_->deck().takeFromHand(handIndex);
    state_->spendEnergy(taken->cost());
    playQueue_.enqueueBack(taken, state_->player().id(), targetId);
    state_->addLog("入队：「" + taken->name() + "」（待结算 " +
                   std::to_string(playQueue_.size()) + " 张）");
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
        
        // 同一目标可能被前一张牌击倒。单体敌人牌仅在结算前检查并按需改选，牌内各效果共用该 ID。（特判）
        std::string targetId = entry.targetId;
        if (entry.card->target() == TargetType::Enemy) {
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

        // 先执行牌效，再触发出牌遗物，最后将这张牌放入弃牌堆。
        state_->addLog("打出「" + entry.card->name() + "」");// 把相关信息添加到state的log_（日志）中
        entry.card->play(*state_, entry.sourceId, targetId);// 调用Card的play方法，将出牌者和目标的战斗实例 ID 传给效果，由效果修改当前战斗状态。
        //注意这里修改的是actor的状态，可能会修改敌人和玩家的血量、护盾、状态等，等待后续syncBattleHp（）把actor的状态同步到battleState中
        //而actor则由BattleState维护，BattleState中有一个vector<unique_ptr<Enemy>> enemies_，保存了所有敌人的指针，BattleState中还有一个Actor player_，保存了玩家的指针
        triggerRelics(RelicTrigger::CardPlayed, entry.card.get(), targetId);
        //Relics运用继承与多态，triggerRelics实际负责由RelicTrigger分发到不同的遗物类中，调用它们的onXXXPlayed（虚函数）方法，传入当前结算的卡牌和目标ID
        state_->deck().moveToDiscard(entry.card);

        // 灰烬舞者：每打出第 3 张牌，对所有存活敌人追加一次连击伤害。
        if (state_->character() == CharacterId::AshDancer) {
            ++cardsPlayedThisTurn_;
            if (cardsPlayedThisTurn_ % 3 == 0) {
                int hitCount = 0;
                for (Enemy* enemy : state_->aliveEnemies()) {
                    if (enemy == nullptr || !enemy->alive()) {
                        continue;
                    }
                    enemy->takeDamage(3);
                    ++hitCount;
                }
                if (hitCount > 0) {
                    state_->addLog("连击：第 " + std::to_string(cardsPlayedThisTurn_) +
                                   " 张牌，对所有敌人造成 3 点伤害");
                }
            }
        }

        // 玩家操作可能改变敌人的判断条件，每张牌结算完立即刷新意图，保证“看到的就是要执行的”。
        refreshEnemyIntents();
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

// 受理结束回合请求，队列中的牌优先结算。
CommandResult BattleEngine::endTurn() {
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
    const int discarded = state_->deck().discardHand();
    state_->addLog("结束回合，弃置 " + std::to_string(discarded) + " 张手牌");

    // 回合结束遗物先结算（例如“发条心脏”抽 1 张，抽到的牌保留到下一回合）。
    triggerRelics(RelicTrigger::TurnEnd);

    // 玩家中毒：回合结束直接扣血，无视护盾。
    const int poison = state_->player().status(StatusType::Poison);
    if (poison > 0) {
        const int hpBefore = state_->player().hp();
        state_->player().tickPoison();
        const int lost = hpBefore - state_->player().hp();
        state_->addLog("中毒发作：失去 " + std::to_string(lost) + " 点生命（无视护盾），剩余 " +
                       std::to_string(state_->player().status(StatusType::Poison)) + " 层");
    }

    checkBattleEnd();
    if (state_->phase() == BattlePhase::Defeat) {
        return;
    }

    beginEnemyTurn();
}

// 让存活敌人依序行动，统一结算敌方中毒，战斗继续时切换到下一回合。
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
        case IntentKind::Attack: {
            const int damage = intent.damage + strength;
            for (int i = 0; i < intent.hits; ++i) {
                const int dealt = state_->player().takeDamage(damage);
                state_->addLog(enemy.name() + " 使用「" + intent.label + "」，造成 " +
                               std::to_string(dealt) + " 点伤害");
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
            state_->player().addStatus(StatusType::Poison, intent.poison);
            state_->addLog(enemy.name() + " 施加了 " + std::to_string(intent.poison) + " 层中毒");
            break;
        }
        case IntentKind::AttackDefend: {
            const int damage = intent.damage + strength;
            const int dealt = state_->player().takeDamage(damage);
            enemy.gainBlock(intent.block);
            state_->addLog(enemy.name() + " 使用「" + intent.label + "」，造成 " +
                           std::to_string(dealt) + " 点伤害并获得 " + std::to_string(intent.block) +
                           " 点护盾");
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
void BattleEngine::refreshEnemyIntents() {
    if (!state_) {
        return;
    }
    for (auto& enemy : state_->enemies()) {
        if (enemy && enemy->alive()) {
            enemy->planIntent(*state_);
        }
    }
}

// switch 看的是引擎传入的事件。每件遗物都收到对应回调，未重写时执行基类空实现。
// Relic::trigger() 只提供标记，在这里不参与筛选。
void BattleEngine::triggerRelics(RelicTrigger trigger, const Card* card,
                                 const std::string& targetId) {
    for (auto& relic : state_->relics()) {
        if (!relic) {
            continue;
        }
        switch (trigger) {
            case RelicTrigger::BattleStart:
                relic->onBattleStart(*state_);
                break;
            case RelicTrigger::CardPlayed:
                if (card != nullptr) {
                    relic->onCardPlayed(*state_, *card, targetId);
                }
                break;
            case RelicTrigger::TurnEnd:
                relic->onTurnEnd(*state_);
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
            state_->deck().moveToDiscard(entry.card);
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
    } else if (!state_->player().alive()) {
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
