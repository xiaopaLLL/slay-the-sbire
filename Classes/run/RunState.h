#pragma once

#include <set>
#include <string>
#include <vector>

#include "core/BattleTypes.h"

namespace sbire {

class BattleState;

// 一局冒险中，玩家从一个地图节点带到下一个节点的数据。
// 图形版与控制台各自的 GameSession 持有一份 RunState，只向界面提供只读访问。
// 地图、随机数、当前战斗由会话另行管理，切场景时无需重建玩家进度。
//
// 生命有两份。开战时 makeBattleSetup 复制本局生命，战斗中由玩家 Actor 承受伤害。
// 流程层将本场结果交给 settleBattle，首次结算写回生命后再发放奖励。
class RunState {
public:
    // 默认构造后已经有守灯人的初始牌和遗物，可以直接用于组装战斗。
    RunState();

    // 开始新的一局。按角色配置覆盖生命、牌组和遗物，清零两项统计。
    // 在原对象上重置，旧奖励不会保留。进入下一场战斗时不要调用此函数。
    // 调用方还要单独重置地图和战斗，图形版的入口是 GameSession::startNewRun。
    void startNewRun(CharacterId character);

    // 当前角色的枚举 ID。开战用它选择角色机制，名称等静态信息从角色库查。
    CharacterId character() const {
        return character_;
    }

    // 上次写入本局的生命值，供地图显示和下次开战使用。
    // 战中要看实时血量，读取 BattleState::player().hp()。
    int hp() const {
        return hp_;
    }

    // 角色基础上限加上本局已获得的加成。营火按这个值计算基础恢复量。
    int maxHp() const {
        return maxHp_;
    }

    // hp 是要保存的最终生命值。若原来有 50 点，setHp(48) 会留下 48 点。
    // 超出范围时取最近的边界值 0 或 maxHp()。战后写回统一通过 settleBattle 防重。
    void setHp(int hp);

    // amount 是希望增加的点数。非正数无效，最多回满，不返回实际增加量。
    // 例如 68/70 时 heal(21) 只增加 2 点。战斗内的治疗由 Actor::heal 处理。
    void heal(int amount);

    // 营火预览、实际治疗和控制台日志共用此值。满血时返回 0。
    int restHealAmount() const;

    // 整局牌组的只读引用。每个元素代表一张牌，同种牌有几张就记录几次 ID。
    // 引用会看到后续追加，若要保留修改前的快照，用 const auto old = run.deck()。
    const std::vector<std::string>& deck() const {
        return deck_;
    }

    // 传入牌种 ID。能创建该牌就追加一张、累计一次新增数并返回 true。
    // 未知 ID 返回 false，两个字段都不变。奖励候选和能否再次领奖由调用方检查。
    bool addCard(const std::string& id);

    // 含初始遗物的只读列表，按获得先后排列。下场战斗按此顺序创建遗物对象。
    const std::vector<std::string>& relics() const {
        return relics_;
    }

    // 传入遗物 ID。未知或已持有时返回 false，列表和生命都不变。
    // 成功时追加 ID 并立即应用获得加成。每场开战触发的效果由引擎另行处理。
    bool addRelic(const std::string& id);

    // 只查询本局是否已经拥有。返回 false 也可能是 ID 未登记。
    bool hasRelic(const std::string& id) const;

    // 成功调用 addCard 的次数。守灯人开局有 10 张牌，此时该值仍为 0。
    int cardsAdded() const {
        return cardsAdded_;
    }

    // 本局已登记的胜场数，包含首领战。结算页直接读取这个计数。
    int battlesWon() const {
        return battlesWon_;
    }

    // 同一局的每个地图节点只能进入一次，因此用节点 ID 识别战斗。
    // 首次结算胜利或失败才写回生命，只有胜利才计数。返回 false 表示没有改动。
    bool settleBattle(int nodeId, const BattleState& battle);
    bool settleBattle(int nodeId, const BattleState& battle, int seat);

private:
    // 以下默认值先于构造函数体生效。实际开局数据由 startNewRun 从角色库加载。
    CharacterId character_ = CharacterId::LanternKeeper;  // 本局选择的角色。
    int maxHp_ = 70;  // 本局生命上限，获得灰烬护符后随之提高。
    int hp_ = 70;     // 本局剩余生命，范围为 [0, maxHp_]。

    // 只保存字符串 ID。战斗中的手牌、弃牌堆和遗物对象都属于单场战斗。
    std::vector<std::string> deck_;    // 按张保存初始牌和后来加入的牌，允许重复。
    std::vector<std::string> relics_;  // 按获得顺序保存，每个 ID 至多出现一次。

    int cardsAdded_ = 0;  // 初始牌不计入，开新局时清零。
    int battlesWon_ = 0;  // 每个获胜节点只计一次，开新局时清零。
    std::set<int> settledBattleNodes_;  // 含胜利和失败，重开后节点 ID 可以重新使用。
};

}  // namespace sbire
