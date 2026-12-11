#include "scenes/RewardScene.h"

#include <string>

#include "core/Card.h"
#include "data/CardLibrary.h"
#include "data/RelicLibrary.h"
#include "run/GameSession.h"
#include "scenes/MapScene.h"
#include "ui/CardWidget.h"
#include "ui/Theme.h"

USING_NS_CC;

Scene* RewardScene::createScene() {
    return RewardScene::create();
}

bool RewardScene::init() {
    if (!Scene::init()) {
        return false;
    }

    auto& session = sbire::GameSession::instance();
    sbireui::addBackground(this);

    auto* title = sbireui::makeLabel("战斗奖励", 34, sbireui::kAccent);
    title->setPosition(Vec2(sbireui::kWidth / 2.0f, 640.0f));
    addChild(title);

    auto* subtitle =
        sbireui::makeLabel("选择一张牌加入牌组，新卡会出现在后续战斗中", 17, sbireui::kMuted);
    subtitle->setPosition(Vec2(sbireui::kWidth / 2.0f, 600.0f));
    addChild(subtitle);

    choices_ = session.rollCardRewards(3);
    if (session.encounter().elite) {
        const auto relics = session.rollRelicRewards(1);
        if (!relics.empty()) {
            eliteRelic_ = relics.front();
        }
    }

    cardLayer_ = Node::create();
    cardLayer_->setPosition(Vec2::ZERO);
    addChild(cardLayer_, 5);

    const float spacing = 170.0f;
    const float startX =
        sbireui::kWidth / 2.0f - static_cast<float>(choices_.size() - 1) * spacing / 2.0f;
    for (std::size_t i = 0; i < choices_.size(); ++i) {
        auto card = sbire::CardLibrary::create(choices_[i]);
        if (!card) {
            continue;
        }
        auto* widget = sbireui::CardWidget::create(*card, true, [this, id = choices_[i]]() {
            scheduleOnce([this, id](float) { chooseCard(id); }, 0.0f, "reward-card");
        });
        widget->setPosition(Vec2(startX + static_cast<float>(i) * spacing, 430.0f));
        cardLayer_->addChild(widget);
    }

    infoLabel_ = sbireui::makeWrappedLabel("", 18, 800.0f, sbireui::kHeal);
    infoLabel_->setAlignment(TextHAlignment::CENTER);
    infoLabel_->setPosition(Vec2(sbireui::kWidth / 2.0f, 260.0f));
    addChild(infoLabel_);

    auto* menu = Menu::create();
    menu->setPosition(Vec2::ZERO);
    addChild(menu);

    auto* skipItem = sbireui::makeButton("跳过卡牌奖励", 20, CC_CALLBACK_1(RewardScene::skip, this),
                                         sbireui::kMuted);
    skipItem->setPosition(Vec2(520.0f, 150.0f));
    menu->addChild(skipItem);

    continueItem_ =
        sbireui::makeButton("继续前进", 24, CC_CALLBACK_1(RewardScene::onContinue, this));
    continueItem_->setPosition(Vec2(760.0f, 150.0f));
    continueItem_->setEnabled(false);
    menu->addChild(continueItem_);

    deckInfoLabel_ = sbireui::makeLabel("当前牌组 " + std::to_string(session.run().deck().size()) +
                                            " 张   遗物 " +
                                            std::to_string(session.run().relics().size()) + " 件",
                                        15, sbireui::kMuted);
    deckInfoLabel_->setPosition(Vec2(sbireui::kWidth / 2.0f, 80.0f));
    addChild(deckInfoLabel_);

    return true;
}

void RewardScene::chooseCard(const std::string& id) {
    if (chosen_) {
        return;
    }
    chosen_ = true;

    std::string message;
    if (auto card = sbire::CardLibrary::create(id)) {
        if (sbire::GameSession::instance().claimCard(id)) {
            message = "已加入牌组：" + card->name();
        }
    }

    grantEliteRelic();
    finishChoice(message);
}

void RewardScene::skip(Ref* /*sender*/) {
    if (chosen_) {
        return;
    }
    chosen_ = true;
    grantEliteRelic();
    finishChoice("已跳过卡牌奖励。");
}

void RewardScene::grantEliteRelic() {
    if (eliteRelic_.empty()) {
        return;
    }
    if (sbire::GameSession::instance().claimRelic(eliteRelic_)) {
        acquiredRelic_ = sbire::relicName(eliteRelic_);
    }
    eliteRelic_.clear();
}

void RewardScene::finishChoice(const std::string& message) {
    if (cardLayer_ != nullptr) {
        cardLayer_->setVisible(false);
    }

    if (infoLabel_ != nullptr) {
        std::string text = message;
        if (!acquiredRelic_.empty()) {
            if (!text.empty()) {
                text += "\n";
            }
            text += "精英奖励：获得遗物「" + acquiredRelic_ + "」";
        }
        if (!text.empty()) {
            infoLabel_->setString(text);
        }
    }

    if (continueItem_ != nullptr) {
        continueItem_->setEnabled(true);
    }

    if (deckInfoLabel_ != nullptr) {
        const auto& run = sbire::GameSession::instance().run();
        deckInfoLabel_->setString("当前牌组 " + std::to_string(run.deck().size()) + " 张   遗物 " +
                                  std::to_string(run.relics().size()) + " 件");
    }
}

void RewardScene::onContinue(Ref* /*sender*/) {
    Director::getInstance()->replaceScene(MapScene::createScene());
}
