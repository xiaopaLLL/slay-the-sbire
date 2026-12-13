#include "services/ResourcePackManager.h"

#include <algorithm>
#include <filesystem>
#include <sstream>
#include <system_error>

#include "cocos2d.h"
#include "core/Card.h"
#include "core/Enemy.h"
#include "data/CharacterLibrary.h"
#include "services/GameSettings.h"

namespace sbireui {
namespace {

constexpr const char* kDefaultPackId = "default";
constexpr const char* kPacksDirPrefix = "packs/";

std::string trimWhitespace(const std::string& input) {
    const std::size_t first = input.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    const std::size_t last = input.find_last_not_of(" \t\r\n");
    return input.substr(first, last - first + 1);
}

std::string stripUtf8Bom(std::string text) {
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB &&
        static_cast<unsigned char>(text[2]) == 0xBF) {
        text.erase(0, 3);
    }
    return text;
}

std::string stripLeadingSlash(std::string path) {
    while (!path.empty() && (path.front() == '/' || path.front() == '\\')) {
        path.erase(0, 1);
    }
    return path;
}

std::string replaceExtension(const std::string& path, const std::string& newExt) {
    const std::size_t slashPos = path.find_last_of("/\\");
    const std::size_t dotPos = path.find_last_of('.');
    if (dotPos == std::string::npos || (slashPos != std::string::npos && dotPos < slashPos)) {
        return path + newExt;
    }
    return path.substr(0, dotPos) + newExt;
}

std::string cardTypeFallbackSound(sbire::CardType type) {
    switch (type) {
        case sbire::CardType::Attack:
            return "audio/cards/default_attack.mp3";
        case sbire::CardType::Skill:
            return "audio/cards/default_skill.mp3";
        case sbire::CardType::Power:
            return "audio/cards/default_power.mp3";
    }
    return {};
}

}  // namespace

ResourcePackManager& ResourcePackManager::instance() {
    static ResourcePackManager manager;
    return manager;
}

void ResourcePackManager::init() {
    refreshPacks();
    const std::string savedPack = GameSettings::instance().texturePack();
    if (hasPack(savedPack)) {
        activePackId_ = savedPack;
    } else {
        activePackId_ = kDefaultPackId;
        GameSettings::instance().setTexturePack(activePackId_);
    }
}

void ResourcePackManager::refreshPacks() {
    packs_.clear();
    imageCache_.clear();
    soundCache_.clear();

    std::vector<std::string> discoveredIds;
    auto addUniqueId = [&discoveredIds](const std::string& id) {
        if (id.empty()) {
            return;
        }
        if (std::find(discoveredIds.begin(), discoveredIds.end(), id) == discoveredIds.end()) {
            discoveredIds.push_back(id);
        }
    };

    addUniqueId(kDefaultPackId);

    auto* fileUtils = cocos2d::FileUtils::getInstance();
    std::vector<std::filesystem::path> candidatePackRoots;

    const std::string fullPacksDir = fileUtils->fullPathForFilename("packs");
    if (!fullPacksDir.empty()) {
        candidatePackRoots.push_back(std::filesystem::u8path(fullPacksDir));
    }

    const std::string defaultMetaPath = fileUtils->fullPathForFilename("packs/default/pack.txt");
    if (!defaultMetaPath.empty()) {
        const auto parent = std::filesystem::u8path(defaultMetaPath).parent_path().parent_path();
        if (!parent.empty()) {
            candidatePackRoots.push_back(parent);
        }
    }

    for (const auto& searchPath : fileUtils->getSearchPaths()) {
        candidatePackRoots.push_back(std::filesystem::u8path(searchPath) / "packs");
    }

    for (const auto& root : candidatePackRoots) {
        std::error_code ec;
        if (!std::filesystem::exists(root, ec) || !std::filesystem::is_directory(root, ec)) {
            continue;
        }
        for (const auto& entry : std::filesystem::directory_iterator(root, ec)) {
            if (ec) {
                break;
            }
            if (!entry.is_directory(ec)) {
                continue;
            }
            const std::string dirName = entry.path().filename().u8string();
            if (!dirName.empty() && dirName.front() != '.') {
                addUniqueId(dirName);
            }
        }
    }

    // 保持 default 在第一位，其余纹理包按 ID 排序以保证 UI 顺序稳定。
    if (discoveredIds.size() > 1) {
        std::sort(discoveredIds.begin() + 1, discoveredIds.end());
    }

    for (const auto& id : discoveredIds) {
        packs_.push_back(readPackMeta(id));
    }
}

const ResourcePackInfo& ResourcePackManager::activePackInfo() const {
    for (const auto& pack : packs_) {
        if (pack.id == activePackId_) {
            return pack;
        }
    }
    static const ResourcePackInfo kFallback{kDefaultPackId, "默认纹理", "基础卡牌插画与音效"};
    return packs_.empty() ? kFallback : packs_.front();
}

bool ResourcePackManager::hasPack(const std::string& packId) const {
    for (const auto& pack : packs_) {
        if (pack.id == packId) {
            return true;
        }
    }
    return false;
}

bool ResourcePackManager::setActivePack(const std::string& packId) {
    if (!hasPack(packId)) {
        return false;
    }
    if (activePackId_ == packId) {
        return false;
    }
    activePackId_ = packId;
    imageCache_.clear();
    soundCache_.clear();
    GameSettings::instance().setTexturePack(activePackId_);
    return true;
}

std::string ResourcePackManager::resolveImage(const std::string& relativePath) const {
    if (relativePath.empty()) {
        return {};
    }
    const std::string clean = stripLeadingSlash(relativePath);
    const auto cached = imageCache_.find(clean);
    if (cached != imageCache_.end()) {
        return cached->second;
    }

    const std::vector<std::string> imageExts = {".png", ".jpg", ".jpeg"};
    std::string result;

    if (activePackId_ != kDefaultPackId) {
        result = resolveInPack(activePackId_, clean, imageExts);
    }
    if (result.empty()) {
        result = resolveInPack(kDefaultPackId, clean, imageExts);
    }
    if (result.empty()) {
        auto* fileUtils = cocos2d::FileUtils::getInstance();
        if (fileUtils->isFileExist(clean)) {
            result = clean;
        }
    }
    imageCache_.emplace(clean, result);
    return result;
}

std::string ResourcePackManager::resolveSound(const std::string& relativePath) const {
    if (relativePath.empty()) {
        return {};
    }
    const std::string clean = stripLeadingSlash(relativePath);
    const auto cached = soundCache_.find(clean);
    if (cached != soundCache_.end()) {
        return cached->second;
    }

    // Windows 端 winmm MCI 原生支持 .mp3 与 .wav；非 Windows 端 AudioEngine 支持 .mp3 与 .ogg。
    const std::vector<std::string> soundExts = {".mp3", ".wav", ".ogg"};
    std::string result;

    if (activePackId_ != kDefaultPackId) {
        result = resolveInPack(activePackId_, clean, soundExts);
    }
    if (result.empty()) {
        result = resolveInPack(kDefaultPackId, clean, soundExts);
    }
    if (result.empty()) {
        auto* fileUtils = cocos2d::FileUtils::getInstance();
        if (fileUtils->isFileExist(clean)) {
            result = clean;
        }
    }
    soundCache_.emplace(clean, result);
    return result;
}

std::string ResourcePackManager::resolveCardImage(const sbire::Card& card) const {
    if (!card.hasImage()) {
        return {};
    }
    return resolveImage(card.imagePath());
}

std::string ResourcePackManager::resolveCardSound(const sbire::Card& card) const {
    if (card.hasSound()) {
        const std::string direct = resolveSound(card.soundPath());
        if (!direct.empty()) {
            return direct;
        }
    }
    const std::string fallback = cardTypeFallbackSound(card.type());
    return fallback.empty() ? std::string{} : resolveSound(fallback);
}

std::string ResourcePackManager::resolvePieceBaseImage(bool isAlly) const {
    return resolveImage(isAlly ? "images/pieces/base_ally.png" : "images/pieces/base_enemy.png");
}

std::string ResourcePackManager::resolveCharacterImage(sbire::CharacterId character) const {
    const std::string key = sbire::characterResourceKey(character);
    if (!key.empty()) {
        const std::string direct = resolveImage("images/characters/" + key + ".png");
        if (!direct.empty()) {
            return direct;
        }
    }
    return resolveImage("images/characters/default.png");
}

std::string ResourcePackManager::resolveEnemyImage(const sbire::Enemy& enemy) const {
    return resolveEnemyImageById(enemy.templateId());
}

std::string ResourcePackManager::resolveEnemyImageById(const std::string& templateId) const {
    if (!templateId.empty()) {
        const std::string direct = resolveImage("images/enemies/" + templateId + ".png");
        if (!direct.empty()) {
            return direct;
        }
    }
    return resolveImage("images/enemies/default.png");
}

std::string ResourcePackManager::resolveInPack(const std::string& packId,
                                               const std::string& relativePath,
                                               const std::vector<std::string>& fallbackExts) const {
    auto* fileUtils = cocos2d::FileUtils::getInstance();
    const std::string prefix = std::string(kPacksDirPrefix) + packId + "/";

    const std::string exact = prefix + relativePath;
    if (fileUtils->isFileExist(exact)) {
        return exact;
    }

    for (const auto& ext : fallbackExts) {
        const std::string candidate = prefix + replaceExtension(relativePath, ext);
        if (candidate != exact && fileUtils->isFileExist(candidate)) {
            return candidate;
        }
    }
    return {};
}

ResourcePackInfo ResourcePackManager::readPackMeta(const std::string& packId) {
    ResourcePackInfo info;
    info.id = packId;
    info.displayName = (packId == kDefaultPackId) ? "默认纹理" : packId;
    info.description = (packId == kDefaultPackId) ? "内置默认卡牌插画与战斗音效" : "自定义纹理包";

    auto* fileUtils = cocos2d::FileUtils::getInstance();
    const std::string metaPath = std::string(kPacksDirPrefix) + packId + "/pack.txt";
    if (!fileUtils->isFileExist(metaPath)) {
        return info;
    }

    const std::string content = stripUtf8Bom(fileUtils->getStringFromFile(metaPath));
    std::istringstream stream(content);
    std::string line;
    while (std::getline(stream, line)) {
        const std::string trimmed = trimWhitespace(line);
        if (trimmed.empty() || trimmed.front() == '#') {
            continue;
        }
        const std::size_t eq = trimmed.find('=');
        if (eq == std::string::npos) {
            continue;
        }
        const std::string key = trimWhitespace(trimmed.substr(0, eq));
        const std::string value = trimWhitespace(trimmed.substr(eq + 1));
        if (key == "name" && !value.empty()) {
            info.displayName = value;
        } else if (key == "description" && !value.empty()) {
            info.description = value;
        }
    }
    return info;
}

}  // namespace sbireui
