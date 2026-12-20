# RunState 保存什么，战后怎样写回

[run 入门](README.md) · [RunState.h](../../../Classes/run/RunState.h#L19) · [RunState.cpp](../../../Classes/run/RunState.cpp#L21) · [三项修复与回归测试](#三项修复与回归测试)

**`RunState` 保存下一场要继承的进度，`BattleState` 保存正在进行的战况。** 战斗中两边的生命值可以不同。读战斗面板时看本场玩家，查下一场的开局生命时看整局进度。

[GameSession](../../../Classes/run/GameSession.h#L78) 持有一份整局进度，`run()` 只提供只读访问。图形版跨场景共用一个会话，[ActRunner](../../../Classes/run/ActRunner.h#L39) 单独持有另一个会话。地图、遭遇、候选和引擎都由会话管理。

## 两份生命分别由谁改

| 时刻 | 整局 `run.hp()` | 本场 `state.player().hp()` |
| --- | --- | --- |
| [开新局](../../../Classes/run/RunState.cpp#L25) | 按角色模板回满，登记初始遗物 | 尚未创建 |
| [组装并开战](battle-builder.md#从三个输入得到一份开战参数) | 提供当前生命和上限 | 用复制来的数值创建玩家 |
| 战斗进行中 | 保留入场时的值 | [伤害](../../../Classes/core/Actor.cpp#L23)和[治疗](../../../Classes/core/Effect.cpp#L79)直接改变本场玩家 |
| 首次结算 | 写入本场剩余生命 | 提供结算依据 |
| 领奖、休息 | 获得生命加成或恢复生命，下场开战从这里读 | 旧战斗即使仍存在，也保留战斗结束时的数值 |

## 一次战斗只结算一次

图形版和[控制台](../../../Classes/run/ActRunner.cpp#L192)都调用 [GameSession::settleBattle](../../../Classes/run/GameSession.cpp#L98)。会话先确认阶段是 `Battle`、引擎已启动，再把当前节点 ID 和战况传给 [RunState::settleBattle](../../../Classes/run/RunState.cpp#L69)。

```mermaid
flowchart TD
    Q{"节点 ID 非负且已分胜负？"} -->|"否"| X(["返回 false · 不写入"])
    Q -->|"是"| I{"首次登记该节点？"}
    I -->|"否"| X
    I -->|"是"| H["写回本场剩余生命"]
    H -->|"胜利"| V["胜场加一"]
    H -->|"败北"| R(["返回 true · 已结算"])
    V --> R

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    classDef outcome fill:#f1ecfa,stroke:#8164ad,stroke-width:1.5px,color:#432d68
    class I engine
    class H,V,R state
    class Q detail
    class X outcome
```

**`true` 表示本次写回成功。** 第一次结算败北也返回 `true`。入口仍需读取 `battle.phase()`，区分 `Victory` 和 `Defeat`。

关键在于检查顺序。`settledBattleNodes_.insert(nodeId).second` 只在首次插入时为真。重复调用在写生命之前就返回，所以旧战斗既不能覆盖领奖后的生命，也不能再加一次胜场。

为什么用节点 ID？当前一局只有一张[地图](run-map.md)，每个战斗节点只进入一次。`RunState` 自己不查地图，调用方必须传对节点。如果以后允许同一节点重战或多层复用编号，就要重新考虑如何区分两场战斗。

## 休息和领奖会改变什么

| 接口 | 什么时候用 | 成功后的变化 |
| --- | --- | --- |
| [setHp](../../../Classes/run/RunState.cpp#L51) | 给出最终生命，战后由结算函数调用 | 将生命限制在零和上限之间。单独调用没有结算防重检查 |
| [restHealAmount](../../../Classes/run/RunState.cpp#L64) | 预览营火可恢复量 | 只计算，取基础恢复量与缺失生命的较小值。基础量为上限的 30% 向下取整，至少一点 |
| [heal](../../../Classes/run/RunState.cpp#L56) | 实际恢复生命 | 只接受正增量，最多回满 |
| [addCard](../../../Classes/run/RunState.cpp#L92) | 追加能由工厂创建的卡牌 | 保存 ID 并累计新增张数，允许同名牌 |
| [addRelic](../../../Classes/run/RunState.cpp#L106) | 加入已登记且[尚未持有](../../../Classes/run/RunState.cpp#L127)的遗物 | 按获得顺序保存 ID。若有永久生命加成，同时增加上限和当前生命，缺失量不变 |

`addCard` 和 `addRelic` 只判断内容能否加入进度。[会话](game-session.md#候选领取与防止重复点击)先验证阶段和候选，写入成功才清空这一批选项。这样既允许整局里有同名牌，又能阻止同一场奖励重复领取。

### 按数值跟一次战后写回

[testRunStateAcrossBattles](../../../tests/test_run.cpp#L350) 把守灯人设为 50/70，先让狼攻击。余烬灯抵消 5 点，角色实扣 2 点。此时本场 48/70，整局仍是 50/70。获胜写回后整局变为 48/70。添加「重击」和「灰烬护符」后，下一场应从 56/78、11 张牌开始。旧战果再次提交会失败，不能把生命覆盖回 48。这里是直接调用进度接口的测试，实际领奖还要满足会话阶段和本轮候选。

## 八个字段与对应接口

[默认构造](../../../Classes/run/RunState.cpp#L21)和[重开进度](../../../Classes/run/RunState.cpp#L25)共用初始化逻辑。重开整个图形版流程时用 [GameSession::startNewRun](../../../Classes/run/GameSession.cpp#L30)，它还会重建地图并清理旧战斗。

| 字段 | 读取位置 | 开局与后续变化 |
| --- | --- | --- |
| `character_` | [character()](../../../Classes/run/RunState.h#L30) | 保存所选角色，用于角色机制和奖励池 |
| `maxHp_` | [maxHp()](../../../Classes/run/RunState.h#L41) | 从角色配置取上限，保留本局永久加成 |
| `hp_` | [hp()](../../../Classes/run/RunState.h#L36) | 开局回满，战后、休息和获得加成时更新 |
| `deck_` | [deck()](../../../Classes/run/RunState.h#L58) | 直接复制初始牌组，按张保存 ID |
| `relics_` | [relics()](../../../Classes/run/RunState.h#L67) | 清空旧列表后登记初始遗物，同一 ID 只保留一次 |
| `cardsAdded_` | [cardsAdded()](../../../Classes/run/RunState.h#L79) | 从零累计成功追加的牌，初始牌不计入 |
| `battlesWon_` | [battlesWon()](../../../Classes/run/RunState.h#L84) | 从零累计胜利，包含首领战 |
| `settledBattleNodes_` | [内部集合](../../../Classes/run/RunState.h#L105) | 新局清空，同时记录已结算的胜利和败北 |

[初始牌组](../../../Classes/run/RunState.cpp#L38)直接从角色模板复制，绕过了 `addCard` 的逐张检查。若初始牌数与组装结果不同，检查[未能创建的 ID](battle-builder.md#最容易漏掉的失败路径)。

调试时，`const auto& deck = run.deck()` 会继续看到原列表的变化。要对比领奖前后，用 `auto before = run.deck()` 保留一份副本。`relics()` 同样返回只读引用。

## 三项修复与回归测试

改动营火或战后结算时，重点检查接近满血和重复提交战果两种情况。

| 原先的触发条件和原因 | 现在应验证的行为 | 回归测试 |
| --- | --- | --- |
| 接近满血时，营火直接展示基础恢复量，忽略生命上限 | 预览和实际恢复共用同一计算，满血时都为零 | [testRestHealing](../../../tests/test_run.cpp#L315) |
| 获得生命加成后再次同步旧战果，覆盖了刚增加的当前生命 | 再次结算被拒绝，下一场继承领奖后的生命和上限 | [testRunStateAcrossBattles](../../../tests/test_run.cpp#L350) |
| 旧的记胜接口每调用一次就累加一次 | 同一节点只计一次，其他节点可继续计胜，败北不计胜，新局允许复用编号 | [testSettlementLifecycle](../../../tests/test_run.cpp#L329) |

初始进度和奖励接口的常规检查见 [testRunState](../../../tests/test_run.cpp#L102)。
