#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace sbire {
class Card;
class Enemy;
enum class CharacterId;
}

namespace sbireui {

// 单个纹理包/资源包的描述信息，对应 Resources/packs/<id>/ 目录。
struct ResourcePackInfo {
    std::string id;
    std::string displayName;
    std::string description;
};

// 统一管理纹理包发现、切换以及“当前纹理包 -> 默认纹理包 -> 兜底路径”的资源解析链。
// 后续扩展敌人贴图、UI 皮肤、BGM 时可直接复用 resolveImage / resolveSound。
class ResourcePackManager {
public:
    static ResourcePackManager& instance();

    ResourcePackManager(const ResourcePackManager&) = delete;
    ResourcePackManager& operator=(const ResourcePackManager&) = delete;

    // 扫描 Resources/packs/ 目录并同步 GameSettings 中保存的当前纹理包。
    void init();
    void refreshPacks();

    const std::vector<ResourcePackInfo>& packs() const {
        return packs_;
    }
    const std::string& activePackId() const {
        return activePackId_;
    }
    const ResourcePackInfo& activePackInfo() const;

    bool hasPack(const std::string& packId) const;
    bool setActivePack(const std::string& packId);

    // 将相对资源路径（如 "images/cards/strike.png"）解析为 Cocos2d-x 可直接加载的资源路径。
    // 找不到时返回空字符串。
    std::string resolveImage(const std::string& relativePath) const;
    std::string resolveSound(const std::string& relativePath) const;

    // 卡牌专用解析入口：音频在单卡文件缺失时会按卡牌类型回退到默认音效。
    std::string resolveCardImage(const sbire::Card& card) const;
    std::string resolveCardSound(const sbire::Card& card) const;

    // 棋子底座与单位立牌解析入口：均走“当前纹理包 -> default 纹理包 -> 兜底”及扩展名回退链。
    std::string resolvePieceBaseImage(bool isAlly) const;
    std::string resolveCharacterImage(sbire::CharacterId character) const;
    std::string resolveEnemyImage(const sbire::Enemy& enemy) const;
    std::string resolveEnemyImageById(const std::string& templateId) const;

private:
    ResourcePackManager() = default;

    std::string resolveInPack(const std::string& packId, const std::string& relativePath,
                              const std::vector<std::string>& fallbackExts) const;
    static ResourcePackInfo readPackMeta(const std::string& packId);

    std::vector<ResourcePackInfo> packs_;
    std::string activePackId_ = "default";
    mutable std::unordered_map<std::string, std::string> imageCache_;
    mutable std::unordered_map<std::string, std::string> soundCache_;
};

}  // namespace sbireui
