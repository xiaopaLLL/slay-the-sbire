#pragma once

#include <memory>
#include <string>
#include <vector>

namespace sbire {

class Enemy;

// 敌人内容库：把字符串 ID 变成带 AI 的 Enemy 对象。
// hpBonus / strengthBonus 用于精英变体，不改变敌人的基础规则。
std::unique_ptr<Enemy> createEnemy(const std::string& id, int hpBonus = 0, int strengthBonus = 0);
std::vector<std::string> normalEnemyIds();
std::string enemyName(const std::string& id);
bool isKnownEnemy(const std::string& id);

}  // namespace sbire
