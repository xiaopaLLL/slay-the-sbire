# 同一张牌怎样从手牌飞到队列

> **版本说明**　下面涉及 `BattleScene`、`CardPlayQueue` 和动画回调推进结算的段落记录了旧实现。当前单机与联机共用 `BattleEngine::playCard`，页面读取 `CardInfo`，按 `BattleStep` 播放结果。参阅[现行架构](../../../docs/联机/10-单机与联机共用架构.md)。

[UI 导读](README.md) · [场景时序](../scenes/battle-scene.md#出牌时序) · [规则队列](../core/card-play-queue.md) · [卡牌数据](../data/卡牌card模块.md)

## 一张牌有几种标识

假设手里有两张「斩击」。两张的 `Card::id()` 都是 `strike`。若玩家选中第二张，先前排队的「疾行」又抽了牌，界面仍须找到原来的那一张。

| 标识 | 使用位置 | 为什么需要它 |
| --- | --- | --- |
| 牌种 ID | `CardFactory`、整局牌组、资源路径 | 同名牌可以重复，没有区分副本的能力 |
| `const Card*` | [HandView](../../../Classes/ui/HandView.h) 的 `selected_` 和 `widgets_` | 两个独立对象用不同地址。指针只用于比对，不负责释放 |
| 当前手牌下标 | [`selectedIndex`](../../../Classes/ui/HandView.cpp#L34) | 提交前按对象地址重新查，找不到返回 −1。移除一张后下标可以改变 |
| `sequenceId` | [CardPlayEntry](../../../Classes/core/CardPlayQueue.h)、[QueueView](../../../Classes/ui/QueueView.h) | 每次入队单独编号。同一对象洗回后再次打出也会得到新编号，开新战斗从 1 重置 |

## 手牌刷新与点击

[`HandView::refresh`](../../../Classes/ui/HandView.cpp#L44) 核对选中对象是否还在手中，移除不再存在的控件，给新对象创建控件，复用其余控件。可用条件是场景允许操作且能量足够。多张牌的中心间距取 `min(124, 860 / (张数 − 1))`，整体居中。选中牌上移 16，局部 Z 顺序设为 100。

[CardWidget](../../../Classes/ui/CardWidget.cpp#L86) 读取卡名、费用、类型和 `description()`。118 × 168 的卡面内，插画居中裁切到 104 × 60 的比例。资源缺失或精灵创建失败时显示类型名。不可用时遮罩变暗，触摸按下直接返回失败。可用时按下检查父节点坐标里的包围盒，松开触发回调，取消触摸只清按压状态。选中或按压时缩放至 1.06。

同一种控件也在奖励页和设置预览出现。奖励页捕获候选 ID，预览移除触摸监听。只有战斗手牌的回调交给 `HandView`。

## 两套生命周期怎样衔接

1. 规则层持有 `shared_ptr<Card>`，卡牌从 `Deck` 进入 `CardPlayQueue`。`playCard` 成功后，场景把新记录和 [`takeSelected()`](../../../Classes/ui/HandView.cpp#L84) 返回的控件一起传给 `QueueView::enqueue`。
2. `takeSelected` 从哈希表删掉键、清空选择，再用 `retain → removeFromParent → autorelease` 保证换父节点期间控件仍有效。它清掉点击回调和选中外观。`enqueue` 移除触摸监听，加入新的父节点，建立 `sequenceId → CardWidget*` 映射。
3. [`playEnter`](../../../Classes/ui/QueueView.cpp#L97) 把对应控件从 `cards_` 取到 `active_`。飞入时引擎队首仍存在，`refresh` 根据 `activeId_` 跳过这条记录。飞入完成，`CallFunc` 调回场景结算。
4. [`playExit`](../../../Classes/ui/QueueView.cpp#L111) 把活动牌移向弃牌区并缩小淡出，完成后移除控件、清活动标记，再通知场景处理下一项。若本步已经结束战斗，`clear()` 直接移除活动牌和等待牌。规则层的取消与弃置另由 [BattleEngine](../../../Classes/core/BattleEngine.cpp#L441) 执行。

飞入与飞出基础时长各 0.20 秒，等待牌补位为 0.14 秒，各自乘动画倍率且至少 0.04 秒。手牌节点飞向队列中心 (640, 426)，再飞向弃牌区 (250, 34)。这些常量只改变表现节奏。

**排查 `.at()` 找不到键。** `takeSelected` 要求当前指针在 `widgets_` 中。`playEnter` 和 `refresh` 要求每条未激活的规则记录在 `cards_` 中有对应控件。若直接向引擎插队，或在接管控件之前先刷新手牌，两个映射可能失配。
