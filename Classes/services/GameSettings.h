#pragma once

#include <string>

namespace sbireui {

// 图形端本地设置：管理音量、静音、动画速度、性能统计与纹理包选择，并持久化到 UserDefault。
class GameSettings {
public:
    static GameSettings& instance();

    GameSettings(const GameSettings&) = delete;
    GameSettings& operator=(const GameSettings&) = delete;

    void load();
    void save() const;
    void resetToDefaults();

    bool muted() const {
        return muted_;
    }
    void setMuted(bool muted);

    float masterVolume() const {
        return masterVolume_;
    }
    void setMasterVolume(float volume);

    float sfxVolume() const {
        return sfxVolume_;
    }
    void setSfxVolume(float volume);

    float bgmVolume() const {
        return bgmVolume_;
    }
    void setBgmVolume(float volume);

    bool fastAnimation() const {
        return fastAnimation_;
    }
    void setFastAnimation(bool fast);

    bool showDisplayStats() const {
        return showDisplayStats_;
    }
    void setShowDisplayStats(bool show);

    const std::string& texturePack() const {
        return texturePack_;
    }
    void setTexturePack(const std::string& packId);

    float effectiveSfxVolume() const;
    float effectiveBgmVolume() const;
    float battleAnimationScale() const;

private:
    GameSettings() = default;

    bool muted_ = false;
    float masterVolume_ = 0.8f;
    float sfxVolume_ = 0.9f;
    float bgmVolume_ = 0.6f;
    bool fastAnimation_ = false;
    bool showDisplayStats_ = false;
    std::string texturePack_ = "default";
};

}  // namespace sbireui
