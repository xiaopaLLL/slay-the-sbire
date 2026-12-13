// =============================================================================
// 文件：Classes/ui/EnemyWidget.cpp
// 职责：敌人面板控件实现。
// 说明：绘制单个敌人的名字/HP/状态/意图，目标选择时高亮并回传 enemy id。
// 调用关系：被 BattleScene 创建；点击回调进入 BattleScene::onEnemyClicked。
// =============================================================================

#include "ui/EnemyWidget.h"

#include <new>
#include <string>
#include <utility>

#include "core/Enemy.h"
#include "ui/Bar.h"
#include "ui/Theme.h"

namespace sbireui {

// 敌人面板工厂：绘制名字/HP/状态/意图，并绑定点击回调。
EnemyWidget* EnemyWidget::create(const sbire::Enemy& enemy, float width, float height,
                                 Callback onClick) {
    auto* widget = new (std::nothrow) EnemyWidget();
    if (widget && widget->initWith(enemy, width, height, std::move(onClick))) {
        widget->autorelease();
        return widget;
    }
    CC_SAFE_DELETE(widget);
    return nullptr;
}

bool EnemyWidget::initWith(const sbire::Enemy& enemy, float width, float height, Callback onClick) {
    if (!cocos2d::Node::init()) {
        return false;
    }

    id_ = enemy.id();
    onClick_ = std::move(onClick);
    setContentSize(cocos2d::Size(width, height));
    setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));

    border_ = cocos2d::LayerColor::create(kCardBorder, width + 6.0f, height + 6.0f);
    border_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    border_->setPosition(cocos2d::Vec2(-3.0f, -3.0f));
    addChild(border_);

    auto* background = cocos2d::LayerColor::create(kPanel, width, height);
    background->setAnchorPoint(cocos2d::Vec2(0.0f, 0.0f));
    addChild(background);

    nameLabel_ = makeLabel("", 22, kText);
    nameLabel_->setPosition(cocos2d::Vec2(width / 2.0f, height - 26.0f));
    addChild(nameLabel_);

    hpBar_ = Bar::create(width - 40.0f, 18.0f, kDanger);
    hpBar_->setPosition(cocos2d::Vec2(width / 2.0f, height - 58.0f));
    addChild(hpBar_);

    hpLabel_ = makeLabel("", 13, kText);
    hpLabel_->setPosition(cocos2d::Vec2(width / 2.0f, height - 58.0f));
    addChild(hpLabel_);

    statusLabel_ = makeLabel("", 14, kMuted);
    statusLabel_->setPosition(cocos2d::Vec2(width / 2.0f, height - 86.0f));
    addChild(statusLabel_);

    intentLabel_ = makeLabel("", 16, kAccent);
    intentLabel_->setWidth(width - 20.0f);
    intentLabel_->setAlignment(cocos2d::TextHAlignment::CENTER);
    intentLabel_->setPosition(cocos2d::Vec2(width / 2.0f, height - 116.0f));
    addChild(intentLabel_);

    targetHint_ = makeLabel("点击选择目标", 12, kAccent);
    targetHint_->setPosition(cocos2d::Vec2(width / 2.0f, 14.0f));
    targetHint_->setVisible(false);
    addChild(targetHint_);

    auto* listener = cocos2d::EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = [this](cocos2d::Touch* touch, cocos2d::Event*) {
        if (!targetable_ || getParent() == nullptr) {
            return false;
        }
        const cocos2d::Vec2 local = getParent()->convertToNodeSpace(touch->getLocation());
        if (getBoundingBox().containsPoint(local)) {
            setSelected(true);
            return true;
        }
        return false;
    };
    listener->onTouchEnded = [this](cocos2d::Touch*, cocos2d::Event*) {
        setSelected(false);
        if (onClick_) {
            onClick_(id_);
        }
    };
    listener->onTouchCancelled = [this](cocos2d::Touch*, cocos2d::Event*) { setSelected(false); };
    cocos2d::Director::getInstance()->getEventDispatcher()->addEventListenerWithSceneGraphPriority(
        listener, this);

    refresh(enemy);
    return true;
}

// 刷新面板数据；死亡时显示“已倒下”，意图显示“—”。
void EnemyWidget::refresh(const sbire::Enemy& enemy) {
    id_ = enemy.id();
    const bool alive = enemy.alive();

    nameLabel_->setString(enemy.name() + (alive ? "" : "（已倒下）"));
    nameLabel_->setTextColor(alive ? kText : kMuted);
    hpLabel_->setString("HP " + std::to_string(enemy.hp()) + "/" + std::to_string(enemy.maxHp()));
    hpBar_->setRatio(enemy.maxHp() > 0
                         ? static_cast<float>(enemy.hp()) / static_cast<float>(enemy.maxHp())
                         : 0.0f);
    statusLabel_->setString("护盾 " + std::to_string(enemy.block()) + "   中毒 " +
                            std::to_string(enemy.status(sbire::StatusType::Poison)) + "   力量 " +
                            std::to_string(enemy.status(sbire::StatusType::Strength)));
    intentLabel_->setString(alive ? "意图：" + enemy.intent().describe(
                                                  enemy.status(sbire::StatusType::Strength))
                                  : "—");
    targetHint_->setVisible(targetable_ && alive);
}

// 目标选择状态：高亮边框并显示“点击选择目标”，只有此时可点击。
void EnemyWidget::setTargetable(bool targetable) {
    targetable_ = targetable;
    if (border_ != nullptr) {
        border_->setColor(targetable ? cocos2d::Color3B(kAccent.r, kAccent.g, kAccent.b)
                                     : cocos2d::Color3B(kCardBorder.r, kCardBorder.g,
                                                        kCardBorder.b));
    }
    if (targetHint_ != nullptr) {
        targetHint_->setVisible(targetable_);
    }
}

void EnemyWidget::setSelected(bool selected) {
    selected_ = selected;
    if (border_ != nullptr) {
        border_->setColor(selected ? cocos2d::Color3B(kDanger.r, kDanger.g, kDanger.b)
                                   : (targetable_ ? cocos2d::Color3B(kAccent.r, kAccent.g, kAccent.b)
                                                  : cocos2d::Color3B(kCardBorder.r, kCardBorder.g,
                                                                     kCardBorder.b)));
    }
}

}  // namespace sbireui
