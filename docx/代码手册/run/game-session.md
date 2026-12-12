# GameSession 怎样把图形界面的各个场景接起来

[run 入门](README.md) · [GameSession.h](../../../Classes/run/GameSession.h#L19) · [GameSession.cpp](../../../Classes/run/GameSession.cpp#L22) · [控制台 ActRunner](act-runner.md)

**场景接收输入、刷新画面和决定转场，`GameSession` 保留跨场景的数据。** 从地图切到战斗，再从奖励页返回地图，前后的场景对象会变化，但它们通过 [GameSession::instance()](../../../Classes/run/GameSession.cpp#L22) 取得的是同一份会话。

## 跟一次地图点击

[主菜单](../../../Classes/scenes/MainMenuScene.cpp#L68)调用 [startNewRun](../../../Classes/run/GameSession.cpp#L34) 初始化进度和地图，同时清空上场战斗、遭遇和首领标记。传入非零种子可复现相同的初始地图，传入零时会另取随机种子。

[MapScene::onNodeClicked](../../../Classes/scenes/MapScene.cpp#L258) 先检查节点是否在可视区域内。通过后由 [GameSession::enterNode](../../../Classes/run/GameSession.cpp#L46) 处理。下图画出进入有效战斗和其他房间时的区别。

```mermaid
sequenceDiagram
    participant M as MapScene
    participant G as GameSession
    participant R as RunMap
    participant B as BattleEngine
    participant S as BattleScene
    M->>G: enterNode(nodeId)
    G->>R: canEnter(nodeId)
    alt 当前不可达
        G-->>M: false，保留原位置和战斗
    else 当前可达
        G->>R: enter(nodeId)
        Note over G: 清空旧引擎和遭遇
        alt 起点、营火或宝箱
            G-->>M: true
            M->>M: 刷新地图或进入对应场景
        else 普通战、精英战或首领战
            Note over G: 生成遭遇，组装战斗，创建引擎
            G->>B: start(setup)
            G-->>M: true
            M->>S: 创建战斗场景
            S->>G: 取得本场引擎
            S->>B: 读取首轮战况
        end
    end
```

[进入节点成功](../../../Classes/run/GameSession.cpp#L57)后，起点、营火和宝箱也会清理旧战斗。只有战斗节点才会[生成遭遇并组装开战参数](../../../Classes/run/GameSession.cpp#L62)。最后由 [MapScene 按类型切换场景](../../../Classes/scenes/MapScene.cpp#L268)。

### 开战前提

`enterNode` 返回 `true` 表示成功进入节点，`hasBattle()` 表示已持有引擎，`battle().started()` 才能说明这个新引擎已完成开战。

如果[所有敌人模板都无法创建](battle-builder.md#最容易漏掉的失败路径)，引擎会提前返回。[场景初始化](../../../Classes/scenes/BattleScene.cpp#L62)只检查指针，随后[刷新界面](../../../Classes/scenes/BattleScene.cpp#L326)就要读取战况。[逐帧更新](../../../Classes/scenes/BattleScene.cpp#L246)和结算时的 `started()` 检查都更晚。新增遭遇时要确认至少能创建一名有效敌人。

## 哪些数据能带到下一场

| 对象 | 里面是什么 | 什么时候更新或失效 |
| --- | --- | --- |
| [RunState](run-state.md) | 角色、生命、卡牌和遗物 ID、统计、已结算节点 | 切换场景保留。新局重置，战斗结束时只接受该节点的首次结算 |
| [RunMap](run-map.md) | 路线、当前位置和访问标记 | 新局生成。进入节点时就更新位置，进入首领房间和击败首领是两个时刻 |
| `rng_` | 整局的随机数引擎 | 决定遭遇顺序、分配本场种子、抽奖励，开新局时重新初始化 |
| [Encounter](encounter.md) | 敌人配置和精英、首领标记 | 本次战斗和战后奖励共用。下次成功进节点或重开时清空 |
| [BattleEngine](../core/battle-engine.md) | 本场 [BattleState](../core/battle-state.md)、出牌队列、挂起的结束回合请求 | 战斗节点创建。进入下一节点或重开会销毁原引擎，手牌、护盾和中毒不带到下一场 |
| `bossDefeated_` | 是否已击败首领 | 只在首领胜利首次结算后设为真，新局清零 |

`GameSession` 通过 `unique_ptr` 拥有引擎。[BattleScene::init](../../../Classes/scenes/BattleScene.cpp#L56) 取 `&session_->battle()` 借用地址。不要把这个地址或本场对象的引用留给下一场。战后切到奖励场景时旧引擎仍在，领取奖励应修改 `RunState`。

## 为什么按了结束回合还在出牌

[onEndTurn](../../../Classes/scenes/BattleScene.cpp#L686) 向引擎提出结束回合请求。队列为空时直接收尾。有牌时引擎先登记请求，暂停接收新牌，场景继续推进已经入队的牌。

下面只画已受理的结束回合请求。`Idle`、`FlyingIn` 和 `Finishing` 是 [BattleScene::update](../../../Classes/scenes/BattleScene.cpp#L245) 管理的动画状态。引擎负责决定能否继续出牌、还有哪些效果待结算，以及战斗是否结束。

```mermaid
flowchart TD
    A(["onEndTurn()"]) -->|"队列为空，立即执行"| T["执行回合收尾"]
    A -->|"有牌，登记请求"| F["FlyingIn · 开始或继续飞入"]
    F -->|"飞入计时结束"| S["resolveNextCard() · 结算一张"]
    S -->|"已分胜负"| X(["取消余牌和请求，处理战果"])
    S -->|"战斗继续"| V["Finishing · 收起牌面"]
    V -->|"计时结束"| I["Idle · 检查队列"]
    I -->|"还有牌"| F
    I -->|"队列已空，再推进一次"| T
    T --> C["刷新战况并检查胜负"]

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef pending fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    classDef outcome fill:#f1ecfa,stroke:#8164ad,stroke-width:1.5px,color:#432d68
    class S,T,C engine
    class I state
    class F,V pending
    class A detail
    class X outcome
```

[飞入计时结束](../../../Classes/scenes/BattleScene.cpp#L279)时，场景调用 `resolveNextCard()` 结算一张牌，刷新战况并检查胜负。若已经分出胜负，余下的动画只做画面收尾。

**最后一张牌结算完，挂起的回合请求还需要再推进一次。** 如果牌已经打完却没有轮到敌人，先检查动画收起后是否回到 `Idle`，再看[空队列分支](../../../Classes/scenes/BattleScene.cpp#L314)有没有执行。规则层的两个步骤见[单牌结算](../../../Classes/core/BattleEngine.cpp#L153)和[处理挂起请求](../../../Classes/core/BattleEngine.cpp#L170)。

## 结果如何回到地图

[单牌结算](../../../Classes/scenes/BattleScene.cpp#L289)、[延迟结束回合](../../../Classes/scenes/BattleScene.cpp#L319)和[点击结束回合](../../../Classes/scenes/BattleScene.cpp#L705)都可能调用 [checkOutcome](../../../Classes/scenes/BattleScene.cpp#L709)。同一场战斗可能检查多次，只有首次成功结算才安排转场。

| 检查位置 | 检查什么 | 通过后做什么 |
| --- | --- | --- |
| `BattleScene` | `transitioning_` 是否已设置 | 尚未转场时，向会话请求结算 |
| [GameSession::settleBattle](../../../Classes/run/GameSession.cpp#L76) | 是否存在已启动的战斗 | 将当前节点 ID 和本场状态传给进度层 |
| [RunState::settleBattle](run-state.md#一次战斗只结算一次) | 是否已分胜负且首次结算 | 写回生命，胜利才增加胜场 |

会话收到结算成功的返回值后，只有首领胜利才设置 `bossDefeated_`。场景设置 `transitioning_`，清除选择，再按[战果转场](../../../Classes/scenes/BattleScene.cpp#L729)。败北和击败首领都进入结果页，普通战与精英战胜利进入奖励页。主动[回主菜单](../../../Classes/scenes/BattleScene.cpp#L747)会放弃本局。

## 候选、领取与防止重复点击

[rollCardRewards](../../../Classes/run/GameSession.cpp#L91) 和 [rollRelicRewards](../../../Classes/run/GameSession.cpp#L96) 生成候选 ID，后者先排除已持有的遗物。场景保存这次抽取的结果。只有 [claimCard](../../../Classes/run/GameSession.cpp#L111) 或 [claimRelic](../../../Classes/run/GameSession.cpp#L116) 成功后，整局持有列表才会改变。

| 场景 | 玩家能做什么 | 哪一步真正改进度 |
| --- | --- | --- |
| [战后奖励](../../../Classes/scenes/RewardScene.cpp#L44) | 从候选牌中选一张或跳过 | [确认选牌](../../../Classes/scenes/RewardScene.cpp#L102)才加牌，`chosen_` 防止重复确认 |
| 精英战的额外奖励 | 选牌和[跳过](../../../Classes/scenes/RewardScene.cpp#L120)都会继续处理遗物 | [grantEliteRelic](../../../Classes/scenes/RewardScene.cpp#L130) 尝试发放预抽的一件遗物，没有候选就结束 |
| [宝箱](../../../Classes/scenes/TreasureScene.cpp#L38) | 有候选时可领取，也可离开 | [拾取](../../../Classes/scenes/TreasureScene.cpp#L84)时才加入遗物，`picked_` 记录领取状态 |
| [营火](../../../Classes/scenes/RestScene.cpp#L46) | 查看恢复量，休息或离开 | [执行休息](../../../Classes/run/GameSession.cpp#L126)时才按预览使用的同一规则恢复生命 |

**同一场战斗只结算一次，同一页奖励只确认一次，分别由进度层和场景保证。** 会话的领取接口不会再核对传入的 ID 是否属于当次候选。新增领奖入口时，也要处理候选范围和重复提交。

## 一张防御如何改变战况

对比两端的自身技能时，先分清 `sourceId` 和 `targetId`。「防御」的[加盾效果](../../../Classes/core/Effect.cpp#L52)按 `sourceId` 找玩家。随后触发的[毒瓶](../../../Classes/data/RelicLibrary.cpp#L57)却会读取 `targetId`，优先使用仍存活的指定敌人，否则取列表里第一名存活敌人。

图形版点[打出选中](../../../Classes/scenes/BattleScene.cpp#L549)时，自身牌传空串。控制台即使打自身牌也会传入[生命最低的存活敌人](../../../Classes/run/ActRunner.cpp#L479)。当它和列表中第一名存活敌人不同，玩家得到的护盾相同，中毒目标却可能不同。
