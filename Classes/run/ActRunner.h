#pragma once

#include <cstdint>
#include <iosfwd>
#include <string>

#include "run/GameSession.h"

namespace sbire {

// 控制台只负责输入、输出和自动决策。房间推进与战后写回交给独立的 GameSession。
class ActRunner {
public:
    ActRunner(std::istream& in, std::ostream& out, bool autoPlay, std::uint32_t seed,
              CharacterId character = CharacterId::LanternKeeper);

    // 只有会话进入 Victory 才算通关。选路时输入结束或无法推进会提前退出。
    bool run();

private:
    // 外层每一步只处理一个阶段，成功后重新读取会话阶段。
    bool chooseNode();
    bool runBattle();
    bool offerCardReward();
    bool offerRelicReward(const std::string& source);
    void printVictory() const;
    void printMap() const;
    void printBattle() const;
    std::string describeNode(int id) const;

    // 选牌和选敌是两件事。仅需要单体敌人的牌才附加目标 ID。
    int readChoice(int min, int max);
    int chooseAutoCard() const;
    std::string targetForCard(int index) const;

    std::istream& in_;
    std::ostream& out_;
    bool autoPlay_ = false;
    GameSession session_;
};

}  // namespace sbire
