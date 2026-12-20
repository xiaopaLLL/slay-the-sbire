# RunMap 决定下一步能走到哪里

[run 入门](README.md) · [RunMap.h](../../../Classes/run/RunMap.h#L43) · [RunMap.cpp](../../../Classes/run/RunMap.cpp#L535)

**选路看连线，进度看访问标记。** 开局时生成整张地图。之后每走一步，`RunMap` 只更新当前位置和访问标记。两个入口都通过 [GameSession](game-session.md) 进入节点。地图负责检查路线，会话还要检查上一间房是否已经处理完。

## 一次移动如何改变可选路线

[available()](../../../Classes/run/RunMap.cpp#L584) 返回当前可以进入的节点 ID。空地图直接返回空列表。新地图还没有当前位置，第一步只能进入起点。

```mermaid
flowchart TD
    A{"已有当前位置？"} -->|"否"| S["只考虑起点"]
    A -->|"是"| N["只考虑当前位置的 next"]
    S --> Q["available() · 未访问的候选"]
    N --> Q
    Q -->|"canEnter(id)"| B{"ID 在候选中？"}
    B -->|"否"| X(["位置与标记不变"])
    B -->|"是"| E["enter() · 更新位置并标记访问"]
    E -->|"下一次查询"| A

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    classDef outcome fill:#f1ecfa,stroke:#8164ad,stroke-width:1.5px,color:#432d68
    class Q engine
    class E state
    class A,S,N,B detail
    class X outcome
```

[canEnter(id)](../../../Classes/run/RunMap.cpp#L607) 只查询。[enter(id)](../../../Classes/run/RunMap.cpp#L612) 会再检查一次，合法才修改地图。它返回 `void`，两端都调用 [GameSession::enterNode](../../../Classes/run/GameSession.cpp#L43)。只有 `Map` 阶段才允许前进，战斗节点还要先成功开战。

**进入首领房间时，[bossVisited()](../../../Classes/run/RunMap.cpp#L620) 就会变为真。** 要判断是否通关，两端都查 `RunPhase::Victory`。`bossDefeated()` 也读取这个阶段。

## 一个节点里有什么

[MapNode](../../../Classes/run/RunMap.h#L18) 描述地图上的一个位置。[NodeType](../../../Classes/run/RunMap.h#L9) 可取起点、普通战、精英战、营火、宝箱和首领。

| 字段 | 用途 |
| --- | --- |
| `id` | 生成时取当前节点数组长度。连接关系、进入操作和本局战斗结算都用这个编号 |
| `row`、`column` | 在哪一行、哪一列。图形版再把它换算成坐标 |
| `next`、`parents` | 可以往哪走、从哪里来。添加边时同时维护两端 |
| `type` | 进入后该执行哪种流程。具体敌人由 [Encounter](encounter.md) 决定 |
| `visited` | 已经进入过。不会因玩家战败而改回 `false` |

[生成器先创建起点和首领](../../../Classes/run/RunMap.cpp#L185)，再铺中间路线。因此 `id` 只表示身份。用 `id + 1` 找下一站，或根据画面左右顺序猜候选顺序，都可能走错。

- 图形版看得见却点不动时，先查节点是否落在[可视区域](../../../Classes/scenes/MapScene.cpp#L250)，再看它的 ID 是否属于当前的 `available()`。
- 控制台显示从 1 开始的序号。手动选择时，真正交给地图的是 `options[choice - 1]`。

## 地图是怎样生成的

[MapConfig](../../../Classes/run/RunMap.h#L30) 控制地图规模、路径数、房间位置和重试上限。[generate](../../../Classes/run/RunMap.cpp#L535) 每次尝试分别为铺路和房间分配准备随机数。某一步失败会丢弃这次结果，从原始种子和尝试次数推导下一次种子。

```mermaid
flowchart TD
    A(["整理地图配置"]) --> B{"还有尝试次数？"}
    B -->|"没有"| F(["返回备用地图"])
    B -->|"有"| T["用本次种子铺路"]
    T -->|"成功"| R["分配房间类型"]
    R -->|"成功"| V["validate() · 整图检查"]
    V -->|"通过"| G(["返回已验证地图"])
    T -->|"失败"| X["放弃本次结果"]
    R -->|"失败"| X
    V -->|"失败"| X
    X --> B

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef pending fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    classDef outcome fill:#f1ecfa,stroke:#8164ad,stroke-width:1.5px,color:#432d68
    class T,R,V engine
    class G state
    class X pending
    class A,B detail
    class F outcome
```

| 想调整什么 | 读哪段代码 | 要一起考虑的约束 |
| --- | --- | --- |
| 地图规模 | [normalizeConfig](../../../Classes/run/RunMap.cpp#L439) | 行数、列数和路径数都有下限。多条路径可以合流，每行的节点数因此会变化 |
| 路线形状 | [buildTopology](../../../Classes/run/RunMap.cpp#L183) | 向前一行铺路，同坐标复用节点，限制交叉、分叉和过早合流 |
| 是否走得通 | [正反向遍历](../../../Classes/run/RunMap.cpp#L265) | 每个节点都应从起点可达，也能走到首领。首领外至少要有两个合流点 |
| 固定房间 | [assignRoomTypes](../../../Classes/run/RunMap.cpp#L339) | 固定起点、首领和首个战斗行，按配置安排宝箱行与首领前营火行 |
| 精英和额外营火 | [筛选候选位置](../../../Classes/run/RunMap.cpp#L379) | 限制所在行，避开同类父子和共享父节点的同类选项。先放精英，再放营火 |

精英和额外营火的目标数量按未固定节点总数计算。实际分配受位置限制，每类都要成功放置至少两个，否则重试。**统计全图的房间数量，无法推断玩家沿某条路线会遇到几次精英或营火。**

## 改地图时先检查什么

[testRunMap](../../../tests/test_run.cpp#L113) 覆盖固定种子复现、多组默认地图和走到首领的路线。改了配置，建议再对返回的地图执行 [validate(&reason)](../../../Classes/run/RunMap.cpp#L644)。它会报告首个失败原因，包括编号、连边、交叉、可达性和房间限制。

1. **配置可能互相冲突。** 起点至少需要两个出口。若 `maxOutDegree` 小于这个下限，常规生成无法通过。次数用尽后，[备用地图](../../../Classes/run/RunMap.cpp#L464) 会直接返回两条路线，返回前没有再次验证。
2. **查询前先确认 ID 有效。** [node(id)](../../../Classes/run/RunMap.cpp#L574) 找不到节点时返回首个节点。空地图没有可读的首项。判断能否进入时应调用 `canEnter`。

路线正确但房间里的敌人不符合预期，接着看 [Encounter 的生成规则](encounter.md#三类战斗的生成规则)。
