#include "core/BattleEngine.h"

#include <string>
#include <utility>

namespace sbire {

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
    started_ = true;

    state_->deck().shuffle(state_->rng());
    state_->setPhase(BattlePhase::PlayerTurn);
    state_->addLog("战斗开始：遭遇 " + names);

    // 战斗开始：先触发遗物，再让所有敌人计划第一个意图。
    triggerRelics(RelicTrigger::BattleStart);
    refreshEnemyIntents();
    beginPlayerTurn();
}

void BattleEngine::beginPlayerTurn() {
    state_->addLog("第 " + std::to_string(state_->turn()) + " 回合开始");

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

CommandResult BattleEngine::playCard(int handIndex, const std::string& targetId) {
    if (!started_ || state_->phase() != BattlePhase::PlayerTurn) {
        return CommandResult::fail("当前不是玩家回合");
    }

    const auto& hand = state_->deck().hand();
    if (handIndex < 0 || handIndex >= static_cast<int>(hand.size())) {
        return CommandResult::fail("手牌序号无效");
    }

    const auto card = hand[handIndex];
    if (!card) {
        return CommandResult::fail("手牌为空");
    }

    if (state_->energy() < card->cost()) {
        return CommandResult::fail("能量不足（需要 " + std::to_string(card->cost()) + " 点）");
    }

    if (card->target() == TargetType::Enemy) {
        Enemy* target = state_->enemy(targetId);
        if (target == nullptr || !target->alive()) {
            return CommandResult::fail("目标无效");
        }
    }

    // 校验全部通过后才从手牌移除，保证非法操作不消耗卡牌。
    state_->deck().takeFromHand(handIndex);
    state_->spendEnergy(card->cost());
    state_->addLog("打出「" + card->name() + "」");

    card->play(*state_, state_->player().id(), targetId);
    triggerRelics(RelicTrigger::CardPlayed, card.get(), targetId);
    state_->deck().moveToDiscard(card);

    // 玩家操作可能改变敌人的判断条件，立即刷新意图，保证“看到的就是要执行的”。
    refreshEnemyIntents();
    checkBattleEnd();
    return CommandResult::success();
}

CommandResult BattleEngine::endTurn() {
    if (!started_ || state_->phase() != BattlePhase::PlayerTurn) {
        return CommandResult::fail("当前不是玩家回合");
    }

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
        return CommandResult::success();
    }

    beginEnemyTurn();
    return CommandResult::success();
}

void BattleEngine::beginEnemyTurn() {
    state_->addLog("敌方回合");

    // 按数组顺序行动；已经倒下的敌人跳过。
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

    // 所有敌人行动完后，再统一结算敌方中毒。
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

    checkBattleEnd();
    if (state_->phase() != BattlePhase::EnemyTurn) {
        return;
    }

    state_->nextTurn();
    state_->setPhase(BattlePhase::PlayerTurn);
    beginPlayerTurn();
    refreshEnemyIntents();
}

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

bool BattleEngine::finished() const {
    if (!started_ || !state_) {
        return false;
    }
    return state_->phase() == BattlePhase::Victory || state_->phase() == BattlePhase::Defeat;
}

}  // namespace sbire
