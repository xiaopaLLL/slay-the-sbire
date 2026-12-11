#pragma once

#include <memory>
#include <string>
#include <vector>

namespace sbire {

class Enemy;

// 敌人内容库：把模板 ID + 场上唯一 actorId 变成带 AI 的 Enemy 对象。
// actorId 形如 enemy_0 / enemy_1，命令和 UI 都用它定位目标。
std::unique_ptr<Enemy> createEnemy(const std::string& templateId, const std::string& actorId,
                                   int hpBonus = 0, int strengthBonus = 0);
std::vector<std::string> normalEnemyIds();
std::string enemyName(const std::string& id);
bool isKnownEnemy(const std::string& id);

}  // namespace sbire
