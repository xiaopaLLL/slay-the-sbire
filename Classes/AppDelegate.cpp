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

void AppDelegate::initGLContextAttrs() {
    GLContextAttrs attrs = {8, 8, 8, 8, 24, 8, 0};
    GLView::setGLContextAttrs(attrs);
}

bool AppDelegate::applicationDidFinishLaunching() {
    auto director = Director::getInstance();
    auto glview = director->getOpenGLView();
    if (!glview) {
        glview = GLViewImpl::createWithRect(
            "slay-the-sbire", Rect(0, 0, kDesignWidth, kDesignHeight));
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

void AppDelegate::applicationDidEnterBackground() {
    Director::getInstance()->stopAnimation();
    sbireui::AudioService::instance().pauseAll();
}

void AppDelegate::applicationWillEnterForeground() {
    Director::getInstance()->startAnimation();
    sbireui::AudioService::instance().resumeAll();
}
