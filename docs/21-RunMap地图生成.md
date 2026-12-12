# RunMap 地图生成实现（StS 风格）

> 更新时间：2026-12-12
> 代码：`Classes/run/RunMap.h`、`Classes/run/RunMap.cpp`
> 目标：只实现地图生成与结构校验，不处理 Scene 渲染。

---

## 1. 参数

`MapConfig` 默认值尽量贴近 StS1：

| 参数 | 默认值 | 说明 |
|---|---|---|
| `rows` | 15 | 普通层数；`row 0` 起点，`row 16` Boss |
| `columns` | 7 | 列坐标 `0..6` |
| `paths` | 6 | 随机游走路径数 |
| `maxOutDegree` | 3 | 普通节点最多 3 个分叉 |
| `maxInDegree` | 3 | 普通节点最多 3 个汇入 |
| `treasureRow` | 9 | 固定宝箱行 |
| `preBossRestRow` | 15 | Boss 前固定营火行 |
| `maxAttempts` | 80 | 失败重试次数 |

`RunMap::generate(seed, config)` 使用独立 `Rng`，同一 seed 结果完全一致。

---

## 2. 拓扑生成

### 2.1 起点与 Boss

- `row 0`：唯一 `Start` 节点，列坐标 `columns/2`。
- `row rows+1`：唯一 `Boss` 节点。
- 起点出度限制为 2~3；Boss 入度例外，允许最后一层所有节点连入。

### 2.2 六条随机游走

```text
for path in 0..paths-1:
    col = 初始列（前两条不同）
    previous = start
    for row in 1..rows:
        candidates = col-1 / col / col+1
        选择方向，snapTarget() 处理交叉
        next = getOrCreate(row, col')
        若边已存在：直接沿已有路线走
        否则：检查出度/入度，检查“合并过早”
        addEdge(previous, next)
    addEdge(previous, boss)
```

关键规则：

- 每步最多横移 1 列；
- 起点最多 3 个孩子，所以第一层最多 3 个节点；
- 同一 `(row,column)` 的节点合并；
- 新边若与邻居交叉，`snapTarget()` 把目标贴到邻居的目标列；
- 与共同祖先相距不足 3 行的**新合并**会重掷；
- 已有边允许后续路径复用，不重复增加度数。

### 2.3 连通性修复

生成后检查：

- 所有节点从起点可达；
- 所有节点都能到达 Boss；
- 至少 2 个中间合并节点（入度 ≥ 2）；
- 起点出度 2~3，Boss 入度 ≥ 2。

任何一项失败就换子种子重试；连续失败使用兜底图。

---

## 3. 房间类型分配

### 3.1 固定行

| 行 | 类型 |
|---|---|
| `row 1` | 全部 Battle |
| `row treasureRow` | 全部 Treasure |
| `row preBossRestRow` | 全部 Rest |
| `row 0` | Start |
| `row rows+1` | Boss |

### 3.2 配额

剩余开放节点按比例分配：

```text
eliteTarget = clamp(open * 10%, 2, open)
restTarget  = clamp(open * 12%, 2, open)
其余         = Battle
```

分配顺序：先精英，再营火，最后战斗。

### 3.3 位置/相邻限制

- 精英、营火不出现在前 5 层（`row < 6`）；
- 随机营火不出现在最上两层（`row > rows-2`）；
- 精英/营火不能紧接同类型父节点；
- 同一父节点的子节点不能同时是同类型精英/营火；
- 如果子节点已经是同类型，父节点也不能再设为该类型（避免反向相邻）。

---

## 4. 结构校验

`RunMap::validate()` 检查：

```text
[ ] 恰好 1 个 Start、1 个 Boss
[ ] next/parents 双向一致
[ ] 普通节点入度 1..3、出度 1..3
[ ] 起点无父节点、出度 2..3
[ ] Boss 无后继、入度 >= 2
[ ] 边不交叉（同层按源列排序后目标列非递减）
[ ] 所有节点从起点可达、且都能到达 Boss
[ ] 至少 2 个中间合并节点
[ ] 至少 2 个精英、2 个营火
[ ] 固定行类型正确
[ ] 精英/营火位置和父节点规则
```

---

## 5. 兜底图

如果 80 次尝试仍失败，`makeFallback()` 生成一张确定性的两条车道地图：

- 起点 → 两条相邻车道；
- 中途两个合并点；
- 固定宝箱行/营火行；
- 至少 2 个精英、2 个营火；
- 保证 `validate()` 通过，避免游戏卡死。

正常种子下不应触发兜底；`tests/test_run.cpp` 用 100 个种子断言每张图至少有一行 ≥ 3 个节点，防止退化成两条车道。

---

## 6. 与调用方的关系

| 调用方 | 使用方式 |
|---|---|
| `ActRunner` | `RunMap::generate(seed)`；`available()` 选路线；`enter()` 推进 |
| `GameSession` | `map_ = RunMap::generate(actualSeed)` |
| `MapScene` | 读取 `nodes()/available()/node()`；`Start` 节点进入后重新加载地图 |
| `RunMap::available()` | 起点未进入时只返回 Start；进入后返回 2~3 个后继 |

---

## 7. 当前限制

- `MapScene` 仍使用旧的 5 行固定布局，15 层地图的渲染需要下一步适配；本次按要求不处理 Scene。
- `Encounter` 还没有按 `row` 缩放敌人；15 层地图的自动战斗难度尚未平衡，`--auto` 目前会失败。
- 尚未加入 StS 的问号房/商人；当前只有 Battle/Elite/Rest/Treasure/Boss。
- 节点类型配额使用整数百分比，节点数较少时可能略偏离原版比例。
