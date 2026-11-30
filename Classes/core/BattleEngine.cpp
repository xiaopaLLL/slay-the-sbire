#include "core/BattleEngine.h"

#include <memory>
#include <utility>

#include "core/Card.h"
#include "core/Effect.h"
#include "core/Rng.h"

namespace ember {
namespace {

std::shared_ptr<Card> makeCard(std::string id,
                               std::string name,
                               int cost,
                               CardType type,
                               TargetType target,
                               std::vector<std::shared_ptr<Effect>> effects) {
    CardDef def;
    def.id = std::move(id);
    def.name = std::move(name);
    def.cost = cost;
    def.type = type;
    def.target = target;
    def.effects = std::move(effects);
    return std::make_shared<Card>(std::move(def));
}

}  // namespace

void BattleEngine::start(std::uint32_t seed) {
    state_ = BattleState{};
    started_ = true;

    for (int i = 0; i < 5; ++i) {
        state_.deck().addCard(makeCard("strike", "斩击", 1, CardType::Attack,
                                       TargetType::Enemy,
                                       {std::make_shared<DamageEffect>(6)}));
    }
    for (int i = 0; i < 4; ++i) {
        state_.deck().addCard(makeCard("defend", "防御", 1, CardType::Skill,
                                       TargetType::Self,
                                       {std::make_shared<BlockEffect>(5)}));
    }
    state_.deck().addCard(makeCard("poison", "剧毒", 1, CardType::Skill,
                                   TargetType::Enemy,
                                   {std::make_shared<PoisonEffect>(5)}));

    rng_ = Rng(seed);
    state_.deck().shuffle(rng_);
    state_.setPhase(BattlePhase::PlayerTurn);
    beginPlayerTurn();
    state_.addLog("战斗开始：玩家 vs 灰烬狼");
}

void BattleEngine::beginPlayerTurn() {
    state_.deck().draw(5, rng_);
    state_.setEnergy(3);
}

CommandResult BattleEngine::playCard(int handIndex, const std::string& targetId) {
    if (!started_ || state_.phase() != BattlePhase::PlayerTurn) {
        return CommandResult::fail("当前不是玩家回合");
    }

    const auto& hand = state_.deck().hand();
    if (handIndex < 0 || handIndex >= static_cast<int>(hand.size())) {
        return CommandResult::fail("手牌序号无效");
    }

    const auto card = hand[handIndex];
    if (!card) {
        return CommandResult::fail("手牌为空");
    }

    if (state_.energy() < card->cost()) {
        return CommandResult::fail("能量不足");
    }

    if (card->target() == TargetType::Enemy) {
        const Actor* target = state_.findActor(targetId);
        if (target == nullptr || !target->alive()) {
            return CommandResult::fail("目标无效");
        }
    }

    // 校验全部通过后才从手牌移除，保证非法操作不消耗卡牌。
    state_.deck().takeFromHand(handIndex);
    state_.spendEnergy(card->cost());
    card->play(state_, state_.player().id(), targetId);
    state_.deck().moveToDiscard(card);
    state_.addLog("打出 " + card->name());

    checkBattleEnd();
    return CommandResult::success();
}

CommandResult BattleEngine::endTurn() {
    if (!started_ || state_.phase() != BattlePhase::PlayerTurn) {
        return CommandResult::fail("当前不是玩家回合");
    }

    state_.setPhase(BattlePhase::EnemyTurn);
    state_.deck().discardHand();

    // 玩家回合结束：先结算玩家身上的中毒（无视护盾）。
    state_.player().tickPoison();
    checkBattleEnd();
    if (state_.phase() == BattlePhase::Defeat) {
        return CommandResult::success();
    }

    // 敌人固定攻击意图：造成 7 点伤害。
    if (state_.enemy().alive()) {
        state_.player().takeDamage(7);
        state_.addLog("灰烬狼攻击：7 点伤害");
    }

    state_.enemy().tickPoison();
    checkBattleEnd();
    if (state_.phase() == BattlePhase::Victory) {
        return CommandResult::success();
    }

    state_.nextTurn();
    state_.setPhase(BattlePhase::PlayerTurn);
    beginPlayerTurn();
    state_.addLog("第 " + std::to_string(state_.turn()) + " 回合开始");
    return CommandResult::success();
}

void BattleEngine::checkBattleEnd() {
    if (!state_.enemy().alive()) {
        state_.setPhase(BattlePhase::Victory);
        state_.addLog("战斗胜利");
    } else if (!state_.player().alive()) {
        state_.setPhase(BattlePhase::Defeat);
        state_.addLog("战斗失败");
    }
}

}  // namespace ember
