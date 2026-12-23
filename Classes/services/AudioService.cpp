#include "services/AudioService.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

#include "cocos2d.h"
#include "core/CardInfo.h"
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

constexpr std::size_t kMaxSfxSlots = 24;
constexpr const wchar_t* kBgmAlias = L"sbire_bgm";

struct MciSlot {
    std::wstring alias;
    std::wstring loadedPath;
    bool open = false;
};

enum class MciCommandType {
    PreloadSfx,
    PlaySfx,
    PlayBgm,
    StopBgm,
    SetBgmVolume,
    PauseAll,
    ResumeAll,
    UncacheAll,
    Shutdown,
};

struct MciCommand {
    MciCommandType type = MciCommandType::PlaySfx;
    std::wstring path;
    int volume = 1000;
    bool loop = false;
};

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

// 后台单线程 MCI 执行器：
// Windows MCI open/play 同步阻塞主线程可达 80~250ms 且具有线程亲和性，
// 将全部 MCI 调用隔离到独立后台线程后，主渲染线程零阻塞且每张牌结算节拍稳定。
class WinMciWorker {
public:
    WinMciWorker() {
        for (std::size_t i = 0; i < kMaxSfxSlots; ++i) {
            sfxSlots_[i].alias = L"sbire_sfx_" + std::to_wstring(i);
        }
    }

    ~WinMciWorker() {
        stop();
    }

    void ensureStarted() {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!running_) {
            running_ = true;
            worker_ = std::thread(&WinMciWorker::threadMain, this);
        }
    }

    void post(MciCommand cmd) {
        ensureStarted();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (cmd.type == MciCommandType::PreloadSfx) {
                // 合并同路径预加载请求（取较大并发通道数），放在队列末尾以免阻塞实时播音。
                for (auto& existing : queue_) {
                    if (existing.type == MciCommandType::PreloadSfx && existing.path == cmd.path) {
                        existing.volume = std::max(existing.volume, cmd.volume);
                        return;
                    }
                }
                queue_.push_back(std::move(cmd));
            } else if (cmd.type == MciCommandType::PlaySfx) {
                // 实时播音优先插入到未执行的 PreloadSfx 之前，保证零排队滞后。
                auto insertPos = queue_.end();
                for (auto it = queue_.begin(); it != queue_.end(); ++it) {
                    if (it->type == MciCommandType::PreloadSfx) {
                        insertPos = it;
                        break;
                    }
                }
                queue_.insert(insertPos, std::move(cmd));
                if (queue_.size() > 32) {
                    for (auto it = queue_.begin(); it != queue_.end(); ++it) {
                        if (it->type == MciCommandType::PlaySfx) {
                            queue_.erase(it);
                            break;
                        }
                    }
                }
            } else {
                queue_.push_back(std::move(cmd));
            }
        }
        cv_.notify_one();
    }

    void stop() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!running_) {
                return;
            }
            queue_.push_back(MciCommand{MciCommandType::Shutdown, {}, 0, false});
        }
        cv_.notify_one();
        if (worker_.joinable()) {
            worker_.join();
        }
        std::lock_guard<std::mutex> lock(mutex_);
        running_ = false;
        queue_.clear();
    }

private:
    void threadMain() {
        while (true) {
            MciCommand cmd;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                cv_.wait(lock, [this]() { return !queue_.empty(); });
                cmd = std::move(queue_.front());
                queue_.pop_front();
            }

            if (cmd.type == MciCommandType::Shutdown) {
                closeAll();
                break;
            }
            executeCommand(cmd);
        }
    }

    void executeCommand(const MciCommand& cmd) {
        switch (cmd.type) {
            case MciCommandType::PreloadSfx:
                handlePreloadSfx(cmd.path, std::max(1, cmd.volume));
                break;
            case MciCommandType::PlaySfx:
                handlePlaySfx(cmd.path, cmd.volume);
                break;
            case MciCommandType::PlayBgm:
                handlePlayBgm(cmd.path, cmd.volume, cmd.loop);
                break;
            case MciCommandType::StopBgm:
                handleStopBgm();
                break;
            case MciCommandType::SetBgmVolume:
                if (bgmOpen_) {
                    sendMci(std::wstring(L"setaudio ") + kBgmAlias + L" volume to " +
                            std::to_wstring(cmd.volume));
                }
                break;
            case MciCommandType::PauseAll:
                if (bgmOpen_ && isAliasPlaying(kBgmAlias)) {
                    sendMci(std::wstring(L"pause ") + kBgmAlias);
                    bgmPausedBySystem_ = true;
                }
                for (auto& slot : sfxSlots_) {
                    if (slot.open && isAliasPlaying(slot.alias)) {
                        sendMci(L"pause " + slot.alias);
                    }
                }
                break;
            case MciCommandType::ResumeAll:
                if (bgmOpen_ && bgmPausedBySystem_) {
                    sendMci(std::wstring(L"resume ") + kBgmAlias);
                    bgmPausedBySystem_ = false;
                }
                break;
            case MciCommandType::UncacheAll:
                closeAll();
                break;
            case MciCommandType::Shutdown:
                break;
        }
    }

    void handlePreloadSfx(const std::wstring& widePath, int targetCopies) {
        if (widePath.empty()) {
            return;
        }
        int existingCopies = 0;
        for (const auto& slot : sfxSlots_) {
            if (slot.open && slot.loadedPath == widePath) {
                ++existingCopies;
            }
        }
        while (existingCopies < targetCopies) {
            bool openedOne = false;
            for (auto& slot : sfxSlots_) {
                if (!slot.open) {
                    const std::wstring openCmd =
                        L"open \"" + widePath + L"\" type mpegvideo alias " + slot.alias;
                    if (sendMci(openCmd)) {
                        slot.open = true;
                        slot.loadedPath = widePath;
                        ++existingCopies;
                        openedOne = true;
                    }
                    break;
                }
            }
            if (!openedOne) {
                break;
            }
        }
    }

    void handlePlaySfx(const std::wstring& widePath, int mciVol) {
        if (widePath.empty()) {
            return;
        }
        // 1. 优先复用已打开同一文件且当前空闲的通道（耗时 ~1ms）。
        int matchedOpenIdx = -1;
        for (std::size_t i = 0; i < kMaxSfxSlots; ++i) {
            auto& slot = sfxSlots_[i];
            if (slot.open && slot.loadedPath == widePath) {
                if (matchedOpenIdx < 0) {
                    matchedOpenIdx = static_cast<int>(i);
                }
                if (!isAliasPlaying(slot.alias)) {
                    sendMci(L"setaudio " + slot.alias + L" volume to " + std::to_wstring(mciVol));
                    if (sendMci(L"play " + slot.alias + L" from 0")) {
                        return;
                    }
                    closeSlot(slot);
                }
            }
        }

        // 2. 若同文件通道仍在播放尾音，直接从头重播该已打开通道（~1ms），
        // 避免触发耗时的 MCI close + open（100~250ms）导致音画不同步。
        if (matchedOpenIdx >= 0) {
            auto& slot = sfxSlots_[static_cast<std::size_t>(matchedOpenIdx)];
            if (slot.open) {
                sendMci(L"setaudio " + slot.alias + L" volume to " + std::to_wstring(mciVol));
                if (sendMci(L"play " + slot.alias + L" from 0")) {
                    return;
                }
                closeSlot(slot);
            }
        }

        // 3. 首次打开该文件：优先选未打开通道，其次选空闲通道，最后轮转。
        std::size_t chosen = nextSlot_;
        bool foundEmpty = false;
        for (std::size_t offset = 0; offset < kMaxSfxSlots; ++offset) {
            const std::size_t idx = (nextSlot_ + offset) % kMaxSfxSlots;
            if (!sfxSlots_[idx].open) {
                chosen = idx;
                foundEmpty = true;
                break;
            }
        }
        if (!foundEmpty) {
            for (std::size_t offset = 0; offset < kMaxSfxSlots; ++offset) {
                const std::size_t idx = (nextSlot_ + offset) % kMaxSfxSlots;
                if (!isAliasPlaying(sfxSlots_[idx].alias)) {
                    chosen = idx;
                    break;
                }
            }
        }
        nextSlot_ = (chosen + 1) % kMaxSfxSlots;

        auto& slot = sfxSlots_[chosen];
        closeSlot(slot);

        const std::wstring openCmd =
            L"open \"" + widePath + L"\" type mpegvideo alias " + slot.alias;
        if (!sendMci(openCmd)) {
            return;
        }

        slot.open = true;
        slot.loadedPath = widePath;
        sendMci(L"setaudio " + slot.alias + L" volume to " + std::to_wstring(mciVol));
        if (!sendMci(L"play " + slot.alias + L" from 0")) {
            closeSlot(slot);
        }
    }

    void handlePlayBgm(const std::wstring& widePath, int mciVol, bool loop) {
        if (widePath.empty()) {
            return;
        }
        if (bgmOpen_ && bgmPath_ == widePath && isAliasPlaying(kBgmAlias)) {
            sendMci(std::wstring(L"setaudio ") + kBgmAlias + L" volume to " +
                    std::to_wstring(mciVol));
            return;
        }

        handleStopBgm();
        const std::wstring openCmd =
            L"open \"" + widePath + L"\" type mpegvideo alias " + kBgmAlias;
        if (!sendMci(openCmd)) {
            return;
        }
        bgmOpen_ = true;
        bgmPath_ = widePath;
        bgmPausedBySystem_ = false;
        sendMci(std::wstring(L"setaudio ") + kBgmAlias + L" volume to " + std::to_wstring(mciVol));
        sendMci(std::wstring(L"play ") + kBgmAlias + (loop ? L" from 0 repeat" : L" from 0"));
    }

    void handleStopBgm() {
        if (bgmOpen_) {
            sendMci(std::wstring(L"close ") + kBgmAlias);
            bgmOpen_ = false;
            bgmPath_.clear();
            bgmPausedBySystem_ = false;
        }
    }

    void closeAll() {
        for (auto& slot : sfxSlots_) {
            closeSlot(slot);
        }
        handleStopBgm();
    }

    std::mutex mutex_;
    std::condition_variable cv_;
    std::deque<MciCommand> queue_;
    std::thread worker_;
    bool running_ = false;

    std::array<MciSlot, kMaxSfxSlots> sfxSlots_;
    std::size_t nextSlot_ = 0;
    bool bgmOpen_ = false;
    std::wstring bgmPath_;
    bool bgmPausedBySystem_ = false;
};

WinMciWorker& mciWorker() {
    static WinMciWorker worker;
    return worker;
}

int postWinMciSfx(const std::string& resolvedRelativeOrFull, float volume) {
    const std::string fullUtf8 =
        cocos2d::FileUtils::getInstance()->fullPathForFilename(resolvedRelativeOrFull);
    const std::wstring widePath = utf8ToWideNativePath(fullUtf8);
    if (widePath.empty()) {
        return AudioService::kInvalidAudioId;
    }
    mciWorker().post(MciCommand{MciCommandType::PlaySfx, widePath, toMciVolume(volume), false});
    return 1;
}

void postWinMciPreload(const std::string& resolvedRelativeOrFull, int copies) {
    const std::string fullUtf8 =
        cocos2d::FileUtils::getInstance()->fullPathForFilename(resolvedRelativeOrFull);
    const std::wstring widePath = utf8ToWideNativePath(fullUtf8);
    if (!widePath.empty()) {
        mciWorker().post(
            MciCommand{MciCommandType::PreloadSfx, widePath, std::max(1, std::min(copies, 3)), false});
    }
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
#if defined(_WIN32)
    mciWorker().ensureStarted();
#endif
    applySettings();
}

void AudioService::shutdown() {
    if (!initialized_) {
        return;
    }
#if defined(_WIN32)
    mciWorker().stop();
#else
    CocosAudioEngine::end();
#endif
    bgmAudioId_ = kInvalidAudioId;
    currentBgmRelativePath_.clear();
    currentBgmResolvedPath_.clear();
    initialized_ = false;
}

int AudioService::playCardSfx(const sbire::CardInfo& card) {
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
    return postWinMciSfx(resolved, volume);
#else
    return CocosAudioEngine::play2d(resolved, false, volume);
#endif
}

void AudioService::preloadCardSfx(const sbire::CardInfo& card, int copies) {
    if (!initialized_) {
        init();
    }
    const std::string resolved = ResourcePackManager::instance().resolveCardSound(card);
    if (resolved.empty()) {
        return;
    }
#if defined(_WIN32)
    postWinMciPreload(resolved, copies);
#else
    (void)copies;
    CocosAudioEngine::preload(resolved);
#endif
}

void AudioService::preloadSfx(const std::string& relativeSoundPath, int copies) {
    if (!initialized_) {
        init();
    }
    if (relativeSoundPath.empty()) {
        return;
    }
    const std::string resolved = ResourcePackManager::instance().resolveSound(relativeSoundPath);
    if (resolved.empty()) {
        return;
    }
#if defined(_WIN32)
    postWinMciPreload(resolved, copies);
#else
    (void)copies;
    CocosAudioEngine::preload(resolved);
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
    return postWinMciSfx(resolved, volume);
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
    currentBgmRelativePath_ = relativeBgmPath;
    currentBgmResolvedPath_ = resolved;
    bgmAudioId_ = 1;
    mciWorker().post(MciCommand{MciCommandType::PlayBgm, widePath,
                                toMciVolume(GameSettings::instance().effectiveBgmVolume()), loop});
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
    mciWorker().post(MciCommand{MciCommandType::StopBgm, {}, 0, false});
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
    mciWorker().post(MciCommand{MciCommandType::SetBgmVolume, {},
                                toMciVolume(GameSettings::instance().effectiveBgmVolume()), false});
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
    mciWorker().post(MciCommand{MciCommandType::PauseAll, {}, 0, false});
#else
    CocosAudioEngine::pauseAll();
#endif
}

void AudioService::resumeAll() {
    if (!initialized_) {
        return;
    }
#if defined(_WIN32)
    mciWorker().post(MciCommand{MciCommandType::ResumeAll, {}, 0, false});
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
    mciWorker().post(MciCommand{MciCommandType::UncacheAll, {}, 0, false});
#else
    CocosAudioEngine::stopAll();
    CocosAudioEngine::uncacheAll();
#endif
    if (!resumeBgm.empty()) {
        playBgm(resumeBgm, true);
    }
}

}  // namespace sbireui
