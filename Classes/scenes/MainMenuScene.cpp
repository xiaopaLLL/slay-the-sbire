// =============================================================================
// 文件：Classes/scenes/MainMenuScene.cpp
// 职责：《杀避尖塔 · Slay-the-sBire》主菜单场景实现。
// =============================================================================

#include "scenes/MainMenuScene.h"

#include <string>

#include "scenes/CoopScene.h"
#include "scenes/SoloSelectScene.h"
#include "services/AudioService.h"
#include "services/ResourcePackManager.h"
#include "ui/GameWidgets.h"
#include "ui/SettingsDialog.h"
#include "ui/Theme.h"

USING_NS_CC;

namespace {

constexpr int kLaughFrames = 8;
constexpr int kShiranuiFrames = 6;

void fitSpriteHeight(Sprite* sprite, float targetHeight) {
    if (!sprite)
        return;
    const auto s = sprite->getContentSize();
    if (s.height > 0.0f) {
        sprite->setScale(targetHeight / s.height);
    }
}

}  // namespace

Scene* MainMenuScene::createScene() {
    return MainMenuScene::create();
}

bool MainMenuScene::init() {
    if (!Scene::init()) {
        return false;
    }

    content_ = Node::create();
    addChild(content_);
    rebuildScene();

    schedule(
        [this](float) {
            auto& pm = sbireui::ResourcePackManager::instance();
            if (leftMascot_ != nullptr) {
                laughFrame_ = (laughFrame_ + 1) % kLaughFrames;
                const auto path =
                    pm.resolveImage("images/mascot/laugh_" + std::to_string(laughFrame_) + ".png");
                if (!path.empty()) {
                    if (auto* tex = Director::getInstance()->getTextureCache()->addImage(path)) {
                        leftMascot_->setTexture(tex);
                        leftMascot_->setTextureRect(
                            Rect(0, 0, tex->getContentSize().width, tex->getContentSize().height));
                    }
                }
            }
            if (rightMascot_ != nullptr) {
                shiranuiFrame_ = (shiranuiFrame_ + 1) % kShiranuiFrames;
                const auto path = pm.resolveImage("images/mascot/shiranui_" +
                                                  std::to_string(shiranuiFrame_) + ".png");
                if (!path.empty()) {
                    if (auto* tex = Director::getInstance()->getTextureCache()->addImage(path)) {
                        rightMascot_->setTexture(tex);
                        rightMascot_->setTextureRect(
                            Rect(0, 0, tex->getContentSize().width, tex->getContentSize().height));
                    }
                }
            }
        },
        0.13f, "mascot_anim");

    return true;
}

void MainMenuScene::rebuildScene() {
    content_->removeAllChildren();
    leftMascot_ = nullptr;
    rightMascot_ = nullptr;

    using namespace sbireui;
    using namespace sbireui::widgets;
    auto& pm = ResourcePackManager::instance();

    addBackground(content_, "menu", 54);

    // 标题牌
    panel(content_, kWidth * 0.5f, 578.0f, 540.0f, 146.0f, Color4B(20, 14, 34, 178));
    panel(content_, kWidth * 0.5f, 651.0f, 540.0f, 4.0f, kAccent);
    panel(content_, kWidth * 0.5f, 505.0f, 540.0f, 2.0f, Color4B(255, 222, 68, 125));

    auto* title = makeLabel("杀 避 尖 塔", 72, kAccent);
    title->enableOutline(Color4B(46, 24, 10, 255), 3);
    title->setPosition(Vec2(kWidth * 0.5f, 602.0f));
    title->runAction(RepeatForever::create(
        Sequence::create(ScaleTo::create(1.2f, 1.035f), ScaleTo::create(1.2f, 0.985f), nullptr)));
    content_->addChild(title, 5);

    auto* engTitle = makeLabel("Slay-the-sBire", 30, kHeal);
    engTitle->enableOutline(Color4B(14, 28, 18, 255), 2);
    engTitle->setPosition(Vec2(kWidth * 0.5f, 536.0f));
    content_->addChild(engTitle, 5);

    // 左侧动态捧腹奶蛙（点击发声，不弹窗文字）
    const auto laughImg = pm.resolveImage("images/mascot/laugh_0.png");
    if (!laughImg.empty()) {
        leftMascot_ = Sprite::create(laughImg);
        if (leftMascot_) {
            fitSpriteHeight(leftMascot_, 255.0f);
            leftMascot_->setPosition(Vec2(220.0f, 325.0f));
            leftMascot_->runAction(RepeatForever::create(
                Sequence::create(RotateTo::create(0.75f, -5.0f), RotateTo::create(0.75f, 5.0f),
                                 nullptr)));
            content_->addChild(leftMascot_, 6);

            auto* touchLeft = EventListenerTouchOneByOne::create();
            touchLeft->onTouchBegan = [this](Touch* t, Event*) {
                if (settingsOpen_ || !leftMascot_)
                    return false;
                const auto p = content_->convertToNodeSpace(t->getLocation());
                if (leftMascot_->getBoundingBox().containsPoint(p)) {
                    playMascotVoice("audio/sfx/laugh.mp3", false);
                    return true;
                }
                return false;
            };
            getEventDispatcher()->addEventListenerWithSceneGraphPriority(touchLeft, leftMascot_);
        }
    }

    // 右侧动态不知火蛙（点击交替播放安迪 / 嘎嘎提拉赛，不弹窗文字）
    const auto shiranuiImg = pm.resolveImage("images/mascot/shiranui_0.png");
    if (!shiranuiImg.empty()) {
        rightMascot_ = Sprite::create(shiranuiImg);
        if (rightMascot_) {
            fitSpriteHeight(rightMascot_, 265.0f);
            rightMascot_->setPosition(Vec2(1060.0f, 328.0f));
            rightMascot_->runAction(RepeatForever::create(
                Sequence::create(MoveBy::create(0.85f, Vec2(0.0f, 8.0f)),
                                 MoveBy::create(0.85f, Vec2(0.0f, -8.0f)), nullptr)));
            content_->addChild(rightMascot_, 6);

            auto* touchRight = EventListenerTouchOneByOne::create();
            touchRight->onTouchBegan = [this](Touch* t, Event*) {
                if (settingsOpen_ || !rightMascot_)
                    return false;
                const auto p = content_->convertToNodeSpace(t->getLocation());
                if (rightMascot_->getBoundingBox().containsPoint(p)) {
                    const bool andy = (voiceToggle_++ % 2) == 0;
                    playMascotVoice(andy ? "audio/sfx/andy.mp3" : "audio/sfx/kakatte.mp3", true);
                    return true;
                }
                return false;
            };
            getEventDispatcher()->addEventListenerWithSceneGraphPriority(touchRight, rightMascot_);
        }
    }

    // 角落客串的奶狗、奶蛋、奶豆
    auto addPeeker = [this, &pm](const std::string& rel, float x, float y, float h, float delay) {
        const auto p = pm.resolveImage(rel);
        if (p.empty())
            return;
        if (auto* sp = Sprite::create(p)) {
            fitSpriteHeight(sp, h);
            sp->setPosition(Vec2(x, y));
            sp->runAction(RepeatForever::create(Sequence::create(
                DelayTime::create(delay), MoveBy::create(1.1f, Vec2(0.0f, 9.0f)),
                MoveBy::create(1.1f, Vec2(0.0f, -9.0f)), nullptr)));
            content_->addChild(sp, 4);
        }
    };
    addPeeker("images/mascot/peek_naigou.png", 98.0f, 96.0f, 122.0f, 0.0f);
    addPeeker("images/mascot/peek_naidan.png", 1182.0f, 96.0f, 112.0f, 0.35f);
    addPeeker("images/mascot/peek_naidou.png", 268.0f, 558.0f, 86.0f, 0.6f);
    addPeeker("images/mascot/peek_top.png", 1018.0f, 556.0f, 88.0f, 0.2f);

    // 中央主入口按钮
    button(
        content_, kWidth * 0.5f, 408.0f, 320.0f, "单人模式",
        [this] {
            if (!settingsOpen_) {
                Director::getInstance()->replaceScene(SoloSelectScene::create());
            }
        },
        kAccent, 54.0f, 26);

    button(
        content_, kWidth * 0.5f, 336.0f, 320.0f, "双人联机",
        [this] {
            if (!settingsOpen_) {
                Director::getInstance()->replaceScene(CoopScene::create());
            }
        },
        kHeal, 54.0f, 25);

    button(
        content_, kWidth * 0.5f, 264.0f, 320.0f, "设 置",
        [this] { onSettings(nullptr); }, kBlock, 50.0f, 23);

    button(
        content_, kWidth * 0.5f, 196.0f, 320.0f, "退 出",
        [this] { onQuit(nullptr); }, kMuted, 46.0f, 21);
}

void MainMenuScene::playMascotVoice(const std::string& soundPath, bool rightMascot) {
    sbireui::AudioService::instance().playSound(soundPath);

    if (auto* target = rightMascot ? rightMascot_ : leftMascot_) {
        const float baseScale = target->getScale();
        target->runAction(Sequence::create(
            ScaleTo::create(0.08f, baseScale * 1.16f, baseScale * 0.88f),
            ScaleTo::create(0.10f, baseScale * 0.94f, baseScale * 1.12f),
            ScaleTo::create(0.10f, baseScale, baseScale), nullptr));
    }
}

void MainMenuScene::onSettings(Ref* /*sender*/) {
    if (settingsOpen_) {
        return;
    }
    settingsOpen_ = true;
    const std::string packBefore = sbireui::ResourcePackManager::instance().activePackId();
    auto* dialog = sbireui::SettingsDialog::create([this, packBefore]() {
        settingsOpen_ = false;
        if (sbireui::ResourcePackManager::instance().activePackId() != packBefore) {
            rebuildScene();
        }
    });
    if (dialog != nullptr) {
        addChild(dialog, 100);
    } else {
        settingsOpen_ = false;
    }
}

void MainMenuScene::onQuit(Ref* /*sender*/) {
    if (settingsOpen_) {
        return;
    }
    Director::getInstance()->end();
}
