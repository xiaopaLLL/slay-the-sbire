# CardPlayQueue 模块

> **版本说明**　下面涉及 `BattleScene`、`CardPlayQueue` 和动画回调推进结算的段落记录了旧实现。当前单机与联机共用 `BattleEngine::playCard`，页面读取 `CardInfo`，按 `BattleStep` 播放结果。参阅[现行架构](../../../docs/联机/10-单机与联机共用架构.md)。

[core 入门](README.md) · [手册目录](../README.md#按模块找文档)

`CardPlayQueue` 是 `BattleEngine` 持有的**待结算出牌队列**。出牌通过校验后，引擎从 `Deck` 取走手牌并扣费，再把这次出牌排进队列。轮到它时，引擎取出记录，执行牌效和出牌遗物，最后把牌送入弃牌堆。[出牌入队](../../../Classes/core/BattleEngine.cpp#L108) · [出队与结算](../../../Classes/core/BattleEngine.cpp#L132) · [三堆牌](deck.md)

两个入口共用队列实现，各自拥有独立的战斗。图形版 [BattleScene::processQueue](../../../Classes/scenes/BattleScene.cpp#L148) 安排飞入动画，完成后由 `resolveCard()` 调用 `resolveNextCard()`，飞出完成再尝试推进。详见[动画与队列](../scenes/battle-scene.md)。控制台 [ActRunner::runBattle](../../../Classes/run/ActRunner.cpp#L126) 每次成功出牌后就调用 `flushPlayQueue()`。队列本身运行在调用方线程上。

## 队首由谁取走

把队列看成引擎与界面共用的一排出牌记录。虚线表示只查看，实线表示记录或卡牌的移动。图中两条到达弃牌堆的路径，只有一条会执行牌效。

```mermaid
flowchart TD
    P["引擎受理出牌"] -->|"enqueueBack()"| Q["CardPlayQueue"]
    Q -.->|"peekFront()"| V["界面预览队首"]
    Q -->|"popFront()"| S["引擎取走一条"]
    Q -->|"终局时 clear()"| C["领回剩余记录"]
    S --> A["执行牌效与遗物回调"]
    A --> D["Deck · 弃牌堆"]
    C -->|"跳过牌效"| D

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef pending fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    class P,S,A engine
    class D state
    class Q,C pending
    class V detail
```

## 一条记录保存什么

```cpp
struct CardPlayEntry {
    std::uint64_t sequenceId = 0;  // 按入队先后分配的记录编号，0 表示尚未分配。
    std::shared_ptr<Card> card;    // 已从手牌移出的卡牌，队列暂时持有它。
    std::string sourceId;         // 出牌者的本场实例 ID，例如 player。
    std::string targetId;         // 提交出牌时指定的目标实例 ID，可以为空。
};
```

外层 `std::deque<CardPlayEntry>` 管记录的顺序，可以在两端插入。记录里的 `std::shared_ptr<Card>` 持有那张实际打出的牌。比如手牌 `[A, B, C]` 里选了下标 `1` 的 B，移走后 C 会占据下标 `1`，已经入队的记录仍指向 B。抽牌或再次出牌也不会影响待结算记录指向的卡牌。[队列定义](../../../Classes/core/CardPlayQueue.h#L15) · [移出手牌](../../../Classes/core/Deck.cpp#L66)

## 队列顺序和编号

常规出牌用 `enqueueBack()` 追加到队尾，引擎用 `popFront()` 取队首。先后打出 A、B、C，就按 **A → B → C** 取出，也就是先进先出（FIFO）。`enqueueFront()` 可以把一条记录放到最前面，目前常规出牌走的是队尾入口。[常规出牌](../../../Classes/core/BattleEngine.cpp#L110) · [队首插入](../../../Classes/core/CardPlayQueue.cpp#L33)

`sequenceId` 记录**入队先后**，实际取牌顺序由**队列位置**决定。比如 A、B 从队尾入队，拿到编号 `1`、`2`。如果 C 从队首入队，它拿到新编号 `3`，此时从队首到队尾是 `[C(3), A(1), B(2)]`，下一张取 C。[队列操作测试](../../../tests/test_battle.cpp#L274)

## 引擎什么时候取牌和清队列

1. **显示下一张牌。** 界面可用 `peekFront()` 读取队首准备动画，也可用 `entries()` 展示全部待结算牌。真正取走记录的是引擎的 `popFront()`。[界面读取队首](../../../Classes/scenes/BattleScene.cpp#L151) · [待结算列表](../../../Classes/scenes/BattleScene.cpp#L203)
2. **结算一张牌。** `resolveNextCard()` 取出队首，按记录中的出牌者和目标结算。若单体敌人牌的原目标已倒下，引擎会选第一个仍存活的敌人。牌效和出牌遗物处理完后，这张牌进入弃牌堆。[选目标与结算](../../../Classes/core/BattleEngine.cpp#L132)
3. **等待结束回合。** 队列有牌时点结束回合，引擎先记下请求。最后一张牌结算后，战斗若还在继续，下一次推进才执行已登记的结束回合。[登记请求](../../../Classes/core/BattleEngine.cpp#L238) · [队列空后的推进](../../../Classes/core/BattleEngine.cpp#L192)
4. **分出胜负或开启新战斗。** 战斗结束时，引擎用 `clear()` 领回剩余记录，把未结算的牌送入弃牌堆。开启新战斗时用 `reset()` 清空队列，下一条记录从编号 `1` 开始。[取消待结算牌](../../../Classes/core/BattleEngine.cpp#L441) · [开战重置](../../../Classes/core/BattleEngine.cpp#L34)

## CardPlayQueue 接口

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| [enqueueBack](../../../Classes/core/CardPlayQueue.cpp#L15) | `std::shared_ptr<Card> card`、`std::string sourceId`、`std::string targetId` | `std::uint64_t` | 追加到队尾并返回新编号。卡牌为空时返回 `0`，跳过编号分配。 |
| [enqueueFront](../../../Classes/core/CardPlayQueue.cpp#L33) | `std::shared_ptr<Card> card`、`std::string sourceId`、`std::string targetId` | `std::uint64_t` | 插到队首并返回新编号。卡牌为空时返回 `0`，跳过编号分配。 |
| [popFront](../../../Classes/core/CardPlayQueue.cpp#L51) | `CardPlayEntry& outEntry` | `bool` | 取出队首，通过 `outEntry` 交还记录并返回 `true`。队列为空时保留 `outEntry`，返回 `false`。 |
| [peekFront() const](../../../Classes/core/CardPlayQueue.cpp#L62) | 无 | `const CardPlayEntry*` | 借用队首的只读指针，队列为空时返回 `nullptr`。记录被移出后应停止使用该指针。 |
| [clear](../../../Classes/core/CardPlayQueue.cpp#L70) | 无 | `std::vector<CardPlayEntry>` | 按队首到队尾的顺序移出并返回全部记录，保留下一个编号。 |
| [reset](../../../Classes/core/CardPlayQueue.cpp#L81) | 无 | `void` | 清空队列，把下一个编号设为 `1`。 |
| [empty() const](../../../Classes/core/CardPlayQueue.h#L43) | 无 | `bool` | 队列为空时返回 `true`。 |
| [size() const](../../../Classes/core/CardPlayQueue.h#L47) | 无 | `std::size_t` | 返回当前等待处理的记录数。 |
| [entries() const](../../../Classes/core/CardPlayQueue.h#L51) | 无 | `const std::deque<CardPlayEntry>&` | 读取按当前取出顺序排列的队列。 |
