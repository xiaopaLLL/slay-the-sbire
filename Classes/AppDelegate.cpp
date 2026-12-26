// =============================================================================
// 文件：Classes/AppDelegate.cpp
// 职责：应用生命周期入口。
// 说明：创建 GLView、设置 1280x720 设计分辨率，并启动 MainMenuScene；本身不包含战斗规则。
// 调用关系：Cocos2d-x Application -> AppDelegate -> MainMenuScene。
// =============================================================================

#include "AppDelegate.h"

#include "scenes/MainMenuScene.h"
#include "services/AudioService.h"
#include "services/GameSettings.h"
#include "services/ResourcePackManager.h"

USING_NS_CC;

namespace {
constexpr float kDesignWidth = 1280.0f;
constexpr float kDesignHeight = 720.0f;
}  // namespace

AppDelegate::AppDelegate() = default;

AppDelegate::~AppDelegate() {
    sbireui::AudioService::instance().shutdown();
}

// 设置 OpenGL 上下文属性（RGBA/深度/模板）。
void AppDelegate::initGLContextAttrs() {
    GLContextAttrs attrs = {8, 8, 8, 8, 24, 8, 0};
    GLView::setGLContextAttrs(attrs);
}

// 创建窗口、设置 1280x720 设计分辨率、关闭统计、启动 MainMenuScene。
bool AppDelegate::applicationDidFinishLaunching() {
    auto director = Director::getInstance();
    auto glview = director->getOpenGLView();
    if (!glview) {
        glview = GLViewImpl::createWithRect(
            "杀避尖塔 · Slay-the-sBire", Rect(0, 0, kDesignWidth, kDesignHeight));
        director->setOpenGLView(glview);
    }

    auto& settings = sbireui::GameSettings::instance();
    settings.load();
    sbireui::ResourcePackManager::instance().init();
    sbireui::AudioService::instance().init();

    director->setDisplayStats(settings.showDisplayStats());
    director->setAnimationInterval(1.0f / 120.0f);

    glview->setDesignResolutionSize(kDesignWidth, kDesignHeight,
                                    ResolutionPolicy::SHOW_ALL);

    director->runWithScene(MainMenuScene::createScene());
    return true;
}

// 进入后台暂停动画。
void AppDelegate::applicationDidEnterBackground() {
    Director::getInstance()->stopAnimation();
    sbireui::AudioService::instance().pauseAll();
}

// 回前台恢复动画。
void AppDelegate::applicationWillEnterForeground() {
    Director::getInstance()->startAnimation();
    sbireui::AudioService::instance().resumeAll();
}
