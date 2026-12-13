#include "services/GameSettings.h"

#include <algorithm>

#include "cocos2d.h"

namespace sbireui {
namespace {

constexpr const char* kKeyMuted = "settings.muted";
constexpr const char* kKeyMasterVolume = "settings.master_volume";
constexpr const char* kKeySfxVolume = "settings.sfx_volume";
constexpr const char* kKeyBgmVolume = "settings.bgm_volume";
constexpr const char* kKeyFastAnimation = "settings.fast_animation";
constexpr const char* kKeyDisplayStats = "settings.display_stats";
constexpr const char* kKeyTexturePack = "settings.texture_pack";

float clampUnit(float value) {
    return std::max(0.0f, std::min(1.0f, value));
}

}  // namespace

GameSettings& GameSettings::instance() {
    static GameSettings settings;
    return settings;
}

void GameSettings::load() {
    auto* userDefault = cocos2d::UserDefault::getInstance();
    if (userDefault == nullptr) {
        // 某些运行环境（例如首次启动、可写目录不可用）无法创建 UserDefault.xml，
        // 此时保留头文件里的默认值，避免启动阶段空指针崩溃。
        return;
    }
    muted_ = userDefault->getBoolForKey(kKeyMuted, false);
    masterVolume_ = clampUnit(userDefault->getFloatForKey(kKeyMasterVolume, 0.8f));
    sfxVolume_ = clampUnit(userDefault->getFloatForKey(kKeySfxVolume, 0.9f));
    bgmVolume_ = clampUnit(userDefault->getFloatForKey(kKeyBgmVolume, 0.6f));
    fastAnimation_ = userDefault->getBoolForKey(kKeyFastAnimation, false);
    showDisplayStats_ = userDefault->getBoolForKey(kKeyDisplayStats, false);
    texturePack_ = userDefault->getStringForKey(kKeyTexturePack, "default");
    if (texturePack_.empty()) {
        texturePack_ = "default";
    }
}

void GameSettings::save() const {
    auto* userDefault = cocos2d::UserDefault::getInstance();
    if (userDefault == nullptr) {
        return;
    }
    userDefault->setBoolForKey(kKeyMuted, muted_);
    userDefault->setFloatForKey(kKeyMasterVolume, masterVolume_);
    userDefault->setFloatForKey(kKeySfxVolume, sfxVolume_);
    userDefault->setFloatForKey(kKeyBgmVolume, bgmVolume_);
    userDefault->setBoolForKey(kKeyFastAnimation, fastAnimation_);
    userDefault->setBoolForKey(kKeyDisplayStats, showDisplayStats_);
    userDefault->setStringForKey(kKeyTexturePack, texturePack_);
    userDefault->flush();
}

void GameSettings::resetToDefaults() {
    muted_ = false;
    masterVolume_ = 0.8f;
    sfxVolume_ = 0.9f;
    bgmVolume_ = 0.6f;
    fastAnimation_ = false;
    showDisplayStats_ = false;
    texturePack_ = "default";
    save();
}

void GameSettings::setMuted(bool muted) {
    muted_ = muted;
    save();
}

void GameSettings::setMasterVolume(float volume) {
    masterVolume_ = clampUnit(volume);
    save();
}

void GameSettings::setSfxVolume(float volume) {
    sfxVolume_ = clampUnit(volume);
    save();
}

void GameSettings::setBgmVolume(float volume) {
    bgmVolume_ = clampUnit(volume);
    save();
}

void GameSettings::setFastAnimation(bool fast) {
    fastAnimation_ = fast;
    save();
}

void GameSettings::setShowDisplayStats(bool show) {
    showDisplayStats_ = show;
    save();
}

void GameSettings::setTexturePack(const std::string& packId) {
    texturePack_ = packId.empty() ? "default" : packId;
    save();
}

float GameSettings::effectiveSfxVolume() const {
    return muted_ ? 0.0f : clampUnit(masterVolume_ * sfxVolume_);
}

float GameSettings::effectiveBgmVolume() const {
    return muted_ ? 0.0f : clampUnit(masterVolume_ * bgmVolume_);
}

float GameSettings::battleAnimationScale() const {
    return fastAnimation_ ? 0.55f : 1.0f;
}

}  // namespace sbireui
