#pragma once

#include <memory>
#include <string>
#include <vector>

namespace sbire {

class Relic;

// 遗物内容库：按 ID 创建遗物，并提供“获得时”的永久效果信息。
std::unique_ptr<Relic> createRelic(const std::string& id);
std::vector<std::string> allRelicIds();
bool isKnownRelic(const std::string& id);
std::string relicName(const std::string& id);
std::string relicDescription(const std::string& id);

// 获得遗物时对整局生效的加成（例如灰烬护符：最大生命 +8）。
int relicMaxHpBonus(const std::string& id);

}  // namespace sbire
