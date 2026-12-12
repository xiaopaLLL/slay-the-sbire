#include "services/AudioService.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#include "cocos2d.h"
#include "core/Card.h"
#include "services/GameSettings.h"
#include "services/ResourcePackManager.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>
#else
#include "audio/include/AudioEngine.h"
#endif

namespace sbireui {

namespace {
constexpr float kMinAudibleVolume = 0.001f;

#if defined(_WIN32)

constexpr std::size_t kMaxSfxSlots = 8;
constexpr const wchar_t* kBgmAlias = L"sbire_bgm";

struct MciSlot {
    std::wstring alias;
    std::wstring loadedPath;
    bool open = false;
};

struct WinMciState {
    std::array<MciSlot, kMaxSfxSlots> sfxSlots;
    std::size_t nextSlot = 0;
    bool bgmOpen = false;
    std::wstring bgmPath;
    bool bgmPausedBySystem = false;

    WinMciState() {
        for (std::size_t i = 0; i < kMaxSfxSlots; ++i) {
            sfxSlots[i].alias = L"sbire_sfx_" + std::to_wstring(i);
        }
    }
};

WinMciState& mciState() {
    static WinMciState state;
    return state;
}

std::wstring utf8ToWideNativePath(const std::string& utf8Path) {
    if (utf8Path.empty()) {
        return {};
    }
    const int needed =
        MultiByteToWideChar(CP_UTF8, 0, utf8Path.c_str(), static_cast<int>(utf8Path.size()),
                            nullptr, 0);
    if (needed <= 0) {
        return {};
    }
    std::wstring wide(static_cast<std::size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8Path.c_str(), static_cast<int>(utf8Path.size()),
                        wide.data(), needed);
    std::replace(wide.begin(), wide.end(), L'/', L'\\');
    return wide;
}

int toMciVolume(float volume) {
    const float clamped = std::max(0.0f, std::min(1.0f, volume));
    return static_cast<int>(std::lround(clamped * 1000.0f));
}

bool sendMci(const std::wstring& command, std::wstring* response = nullptr) {
    wchar_t buffer[256] = {};
    const MCIERROR err = mciSendStringW(
        command.c_str(), response ? buffer : nullptr,
        response ? static_cast<UINT>(sizeof(buffer) / sizeof(buffer[0])) : 0, nullptr);
    if (response != nullptr) {
        *response = (err == 0) ? std::wstring(buffer) : std::wstring();
    }
    return err == 0;
}

bool isAliasPlaying(const std::wstring& alias) {
    std::wstring mode;
    if (!sendMci(L"status " + alias + L" mode", &mode)) {
        return false;
    }
    return mode == L"playing";
}

void closeSlot(MciSlot& slot) {
    if (slot.open) {
        sendMci(L"close " + slot.alias);
        slot.open = false;
        slot.loadedPath.clear();
    }
}

int playWinMciSfx(const std::string& resolvedRelativeOrFull, float volume) {
    const std::string fullUtf8 =
        cocos2d::FileUtils::getInstance()->fullPathForFilename(resolvedRelativeOrFull);
    const std::wstring widePath = utf8ToWideNativePath(fullUtf8);
    if (widePath.empty()) {
        return AudioService::kInvalidAudioId;
    }

    auto& state = mciState();
    const int mciVol = toMciVolume(volume);

    // 1. 优先复用已打开同一文件且当前空闲的通道，避免重复打开文件带来的开销。
    for (std::size_t i = 0; i < kMaxSfxSlots; ++i) {
        auto& slot = state.sfxSlots[i];
        if (slot.open && slot.loadedPath == widePath && !isAliasPlaying(slot.alias)) {
            sendMci(L"setaudio " + slot.alias + L" volume to " + std::to_wstring(mciVol));
            if (sendMci(L"play " + slot.alias + L" from 0")) {
                return static_cast<int>(i);
            }
            closeSlot(slot);
        }
    }

    // 2. 否则挑选空闲通道（全部在播时按轮转复用最早通道）。
    std::size_t chosen = state.nextSlot;
    for (std::size_t offset = 0; offset < kMaxSfxSlots; ++offset) {
        const std::size_t idx = (state.nextSlot + offset) % kMaxSfxSlots;
        if (!state.sfxSlots[idx].open || !isAliasPlaying(state.sfxSlots[idx].alias)) {
            chosen = idx;
            break;
        }
    }
    state.nextSlot = (chosen + 1) % kMaxSfxSlots;

    auto& slot = state.sfxSlots[chosen];
    closeSlot(slot);

    const std::wstring openCmd =
        L"open \"" + widePath + L"\" type mpegvideo alias " + slot.alias;
    if (!sendMci(openCmd)) {
        return AudioService::kInvalidAudioId;
    }

    slot.open = true;
    slot.loadedPath = widePath;
    sendMci(L"setaudio " + slot.alias + L" volume to " + std::to_wstring(mciVol));
    if (!sendMci(L"play " + slot.alias + L" from 0")) {
        closeSlot(slot);
        return AudioService::kInvalidAudioId;
    }
    return static_cast<int>(chosen);
}

#else
using CocosAudioEngine = cocos2d::experimental::AudioEngine;
#endif

}  // namespace

AudioService& AudioService::instance() {
    static AudioService service;
    return service;
}

void AudioService::init() {
    initialized_ = true;
    applySettings();
}

void AudioService::shutdown() {
    if (!initialized_) {
        return;
    }
#if defined(_WIN32)
    auto& state = mciState();
    for (auto& slot : state.sfxSlots) {
        closeSlot(slot);
    }
    if (state.bgmOpen) {
        sendMci(std::wstring(L"close ") + kBgmAlias);
        state.bgmOpen = false;
        state.bgmPath.clear();
        state.bgmPausedBySystem = false;
    }
#else
    CocosAudioEngine::end();
#endif
    bgmAudioId_ = kInvalidAudioId;
    currentBgmRelativePath_.clear();
    currentBgmResolvedPath_.clear();
    initialized_ = false;
}

int AudioService::playCardSfx(const sbire::Card& card) {
    if (!initialized_) {
        init();
    }
    const float volume = GameSettings::instance().effectiveSfxVolume();
    if (volume <= kMinAudibleVolume) {
        return kInvalidAudioId;
    }

    const std::string resolved = ResourcePackManager::instance().resolveCardSound(card);
    if (resolved.empty()) {
        return kInvalidAudioId;
    }
#if defined(_WIN32)
    return playWinMciSfx(resolved, volume);
#else
    return CocosAudioEngine::play2d(resolved, false, volume);
#endif
}

int AudioService::playSfx(const std::string& relativeSoundPath) {
    if (!initialized_) {
        init();
    }
    const float volume = GameSettings::instance().effectiveSfxVolume();
    if (volume <= kMinAudibleVolume || relativeSoundPath.empty()) {
        return kInvalidAudioId;
    }

    const std::string resolved = ResourcePackManager::instance().resolveSound(relativeSoundPath);
    if (resolved.empty()) {
        return kInvalidAudioId;
    }
#if defined(_WIN32)
    return playWinMciSfx(resolved, volume);
#else
    return CocosAudioEngine::play2d(resolved, false, volume);
#endif
}

void AudioService::playBgm(const std::string& relativeBgmPath, bool loop) {
    if (!initialized_) {
        init();
    }
    if (relativeBgmPath.empty()) {
        stopBgm();
        return;
    }

    const std::string resolved = ResourcePackManager::instance().resolveSound(relativeBgmPath);
    if (resolved.empty()) {
        return;
    }

#if defined(_WIN32)
    const std::string fullUtf8 = cocos2d::FileUtils::getInstance()->fullPathForFilename(resolved);
    const std::wstring widePath = utf8ToWideNativePath(fullUtf8);
    if (widePath.empty()) {
        return;
    }
    auto& state = mciState();
    const int mciVol = toMciVolume(GameSettings::instance().effectiveBgmVolume());

    if (state.bgmOpen && state.bgmPath == widePath && isAliasPlaying(kBgmAlias)) {
        sendMci(std::wstring(L"setaudio ") + kBgmAlias + L" volume to " + std::to_wstring(mciVol));
        return;
    }

    stopBgm();
    const std::wstring openCmd =
        L"open \"" + widePath + L"\" type mpegvideo alias " + kBgmAlias;
    if (!sendMci(openCmd)) {
        return;
    }
    state.bgmOpen = true;
    state.bgmPath = widePath;
    state.bgmPausedBySystem = false;
    currentBgmRelativePath_ = relativeBgmPath;
    currentBgmResolvedPath_ = resolved;
    bgmAudioId_ = 1;
    sendMci(std::wstring(L"setaudio ") + kBgmAlias + L" volume to " + std::to_wstring(mciVol));
    sendMci(std::wstring(L"play ") + kBgmAlias + (loop ? L" from 0 repeat" : L" from 0"));
#else
    if (bgmAudioId_ != kInvalidAudioId && currentBgmResolvedPath_ == resolved &&
        CocosAudioEngine::getState(bgmAudioId_) == CocosAudioEngine::AudioState::PLAYING) {
        CocosAudioEngine::setVolume(bgmAudioId_, GameSettings::instance().effectiveBgmVolume());
        return;
    }

    stopBgm();
    currentBgmRelativePath_ = relativeBgmPath;
    currentBgmResolvedPath_ = resolved;
    bgmAudioId_ =
        CocosAudioEngine::play2d(resolved, loop, GameSettings::instance().effectiveBgmVolume());
#endif
}

void AudioService::stopBgm() {
#if defined(_WIN32)
    auto& state = mciState();
    if (state.bgmOpen) {
        sendMci(std::wstring(L"close ") + kBgmAlias);
        state.bgmOpen = false;
        state.bgmPath.clear();
        state.bgmPausedBySystem = false;
    }
    bgmAudioId_ = kInvalidAudioId;
#else
    if (bgmAudioId_ != kInvalidAudioId) {
        CocosAudioEngine::stop(bgmAudioId_);
        bgmAudioId_ = kInvalidAudioId;
    }
#endif
    currentBgmRelativePath_.clear();
    currentBgmResolvedPath_.clear();
}

void AudioService::applySettings() {
    if (!initialized_) {
        return;
    }
#if defined(_WIN32)
    auto& state = mciState();
    if (state.bgmOpen) {
        const int mciVol = toMciVolume(GameSettings::instance().effectiveBgmVolume());
        sendMci(std::wstring(L"setaudio ") + kBgmAlias + L" volume to " + std::to_wstring(mciVol));
    }
#else
    if (bgmAudioId_ != kInvalidAudioId) {
        const auto state = CocosAudioEngine::getState(bgmAudioId_);
        if (state == CocosAudioEngine::AudioState::PLAYING ||
            state == CocosAudioEngine::AudioState::PAUSED) {
            CocosAudioEngine::setVolume(bgmAudioId_, GameSettings::instance().effectiveBgmVolume());
        } else {
            bgmAudioId_ = kInvalidAudioId;
        }
    }
#endif
}

void AudioService::pauseAll() {
    if (!initialized_) {
        return;
    }
#if defined(_WIN32)
    auto& state = mciState();
    if (state.bgmOpen && isAliasPlaying(kBgmAlias)) {
        sendMci(std::wstring(L"pause ") + kBgmAlias);
        state.bgmPausedBySystem = true;
    }
    for (auto& slot : state.sfxSlots) {
        if (slot.open && isAliasPlaying(slot.alias)) {
            sendMci(L"pause " + slot.alias);
        }
    }
#else
    CocosAudioEngine::pauseAll();
#endif
}

void AudioService::resumeAll() {
    if (!initialized_) {
        return;
    }
#if defined(_WIN32)
    auto& state = mciState();
    if (state.bgmOpen && state.bgmPausedBySystem) {
        sendMci(std::wstring(L"resume ") + kBgmAlias);
        state.bgmPausedBySystem = false;
    }
#else
    CocosAudioEngine::resumeAll();
#endif
}

void AudioService::uncacheAll() {
    if (!initialized_) {
        return;
    }
    const std::string resumeBgm = currentBgmRelativePath_;
    stopBgm();
#if defined(_WIN32)
    auto& state = mciState();
    for (auto& slot : state.sfxSlots) {
        closeSlot(slot);
    }
#else
    CocosAudioEngine::stopAll();
    CocosAudioEngine::uncacheAll();
#endif
    if (!resumeBgm.empty()) {
        playBgm(resumeBgm, true);
    }
}

}  // namespace sbireui
