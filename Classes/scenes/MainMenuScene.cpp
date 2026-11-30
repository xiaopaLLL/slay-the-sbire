#include "scenes/MainMenuScene.h"

#include "scenes/BattleScene.h"

USING_NS_CC;

Scene* MainMenuScene::createScene() {
    return MainMenuScene::create();
}

bool MainMenuScene::init() {
    if (!Scene::init()) {
        return false;
    }

    const auto visibleSize = Director::getInstance()->getVisibleSize();
    const Vec2 origin = Director::getInstance()->getVisibleOrigin();

    auto title = Label::createWithSystemFont("烬途 EmberPath", "Microsoft YaHei", 52);
    title->setPosition(Vec2(origin.x + visibleSize.width / 2,
                            origin.y + visibleSize.height * 0.72f));
    addChild(title);

    auto subtitle = Label::createWithSystemFont(
        "程序设计范式 · 选题三 · 卡牌构筑冒险", "Microsoft YaHei", 20);
    subtitle->setPosition(Vec2(origin.x + visibleSize.width / 2,
                               origin.y + visibleSize.height * 0.62f));
    subtitle->setTextColor(Color4B(180, 180, 180, 255));
    addChild(subtitle);

    auto startItem = MenuItemLabel::create(
        Label::createWithSystemFont("开始单机", "Microsoft YaHei", 28),
        CC_CALLBACK_1(MainMenuScene::onStart, this));

    auto quitItem = MenuItemLabel::create(
        Label::createWithSystemFont("退出", "Microsoft YaHei", 28),
        CC_CALLBACK_1(MainMenuScene::onQuit, this));

    auto menu = Menu::create(startItem, quitItem, nullptr);
    menu->alignItemsVerticallyWithPadding(24.0f);
    menu->setPosition(Vec2(origin.x + visibleSize.width / 2,
                           origin.y + visibleSize.height * 0.36f));
    addChild(menu);

    auto hint = Label::createWithSystemFont(
        "联机大厅将在第二阶段接入", "Microsoft YaHei", 16);
    hint->setPosition(Vec2(origin.x + visibleSize.width / 2, origin.y + 36.0f));
    hint->setTextColor(Color4B(120, 120, 120, 255));
    addChild(hint);

    return true;
}

void MainMenuScene::onStart(Ref* /*sender*/) {
    Director::getInstance()->replaceScene(BattleScene::createScene());
}

void MainMenuScene::onQuit(Ref* /*sender*/) {
    Director::getInstance()->end();
}
