#pragma once

#include <string>

namespace sbire {
struct CardInfo;
}

namespace sbireui {

// 客户端音频播放工具：
// - Windows 端使用系统自带 winmm MCI（支持 .mp3 / .wav 与独立音量控制，不依赖 MSVCR110.dll）；
// - 非 Windows 端使用 Cocos2d-x experimental::AudioEngine。
// 统一经 ResourcePackManager 解析路径，并实时遵循 GameSettings 的静音与音量配置。
class AudioService {
public:
    static constexpr int kInvalidAudioId = -1;

    static AudioService& instance();

    AudioService(const AudioService&) = delete;
    AudioService& operator=(const AudioService&) = delete;

    void init();
    void shutdown();

    // 按当前纹理包解析并播放卡牌结算音效；缺失或静音时安全忽略。
    int playCardSfx(const sbire::CardInfo& card);

    // 播放任意相对路径音效（如 "audio/sfx/laugh.mp3"）。
    int playSound(const std::string& relativePath);

    // 播放 / 停止 / 实时刷新循环背景音乐。
    void playBgm(const std::string& relativePath);
    void stopBgm();
    void refreshBgmVolume();

    // 预加载卡牌音效（后台预打开 MCI 通道，copies 可指定并发叠播通道数）。
    void preloadCardSfx(const sbire::CardInfo& card, int copies = 1);

    // 供 AppDelegate 前后台切换以及纹理包热切换使用。
    void pauseAll();
    void resumeAll();
    void uncacheAll();

private:
    AudioService() = default;

    bool initialized_ = false;
    std::string currentBgmRelative_;
#if !defined(_WIN32)
    int bgmAudioId_ = kInvalidAudioId;
#endif
};

}  // namespace sbireui
