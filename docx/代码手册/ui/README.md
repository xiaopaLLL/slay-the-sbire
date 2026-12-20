# ui｜战斗画面由哪些控件组成

[手册目录](../README.md) · [场景回调](../scenes/battle-scene.md) · [手牌与队列](cards.md) · [棋盘与单位](board.md) · [设置弹窗](settings.md)

`sbireui` 中的控件主要做两件事，读取引擎提供的数据绘制界面，把点击通过 `std::function` 交给场景。要查谁扣血，读 [core](../core/README.md)。要查为什么血条没动，顺着 `BattleScene::refresh → makeUnitViews → UnitWidget → UnitInfoBar → Bar` 查。

## 从场景树找控件

[`BattleScene::buildUI`](../../../Classes/scenes/BattleScene.cpp#L45) 建立以下层次。括号内是同一父节点内部的局部 Z 顺序。

```text
BattleScene
├─ BattleBoardView (5)       棋盘、目标命中检测
│  └─ UnitWidget              底座、立绘、状态反馈
│     └─ UnitInfoBar → Bar   生命、护盾、毒、力量和敌人意图
├─ BattleHUD (15)            顶栏与底栏、提示、操作按钮
│  ├─ Bar                    玩家生命
│  └─ HandView (1)           持有仍在手里的 CardWidget
├─ QueueView (35)            接管已提交的 CardWidget
└─ BattleLogView (50)        队列计数和侧边日志
```

| 想改什么 | 先读哪里 | 要一起检查什么 |
| --- | --- | --- |
| 字体、背景、按钮、设计尺寸 | [Theme.h](../../../Classes/ui/Theme.h) | `makeLabel` 使用 Microsoft YaHei，`makeWrappedLabel` 设置宽度与左对齐。设计尺寸 1280 × 720 还在 [AppDelegate](../../../Classes/AppDelegate.cpp) 定义 |
| 玩家信息、回合、能量、牌堆、按钮 | [BattleHUD.cpp](../../../Classes/ui/BattleHUD.cpp) | 顶栏从战况取玩家信息、遗物和回合，遭遇名称由会话提供。按钮是否启用由场景另行设置 |
| 血条比例 | [Bar.cpp](../../../Classes/ui/Bar.cpp#L48) | 调用方先防止最大生命为 0，`setRatio` 再把比例限制到 0–1，缩放填充层的 X 轴 |
| 手牌重排或连续出牌动画 | [HandView、CardWidget、QueueView](cards.md) | 同一张牌在手中用对象指针查找，入队后用 `sequenceId` 查找 |
| 立绘、意图、选敌、死亡 | [BattleBoardView 与 UnitWidget](board.md) | 先查快照的 `id` 和 `alive`，再查按下与松开是否命中同一个棋子 |
| 选项、拖动、预览 | [SettingsDialog 与输入控件](settings.md) | 设置值保存在 [GameSettings](../services/README.md)，文件查找由 [ResourcePackManager](../services/packs.md) 负责 |

## 日志数字为什么有时比规则队列多一张

[`BattleLogView::refresh`](../../../Classes/ui/BattleLogView.cpp#L133) 从 `BattleState::log()` 拼接最近 **14** 条记录。它用引擎队列去掉 `activeId` 后得到等待列表，再加上 `QueueView` 正在播放的 0 或 1 张。挂起结束请求单列显示。

| 时间点 | 引擎队列 | 画面活动牌 | 按钮显示张数 |
| --- | --- | --- | ---: |
| A 飞入，B 等待 | A、B | A | 2 |
| A 已生效，正在飞出 | B | A | 2 |
| B 飞入 | B | B | 1 |
| B 飞出完成，无后续牌 | 空 | 无 | 0 |

点右上按钮展开或收起面板，也可点关闭按钮或面板左边的遮罩。遮罩吞掉顶栏以下的触摸，面板开关不会暂停引擎或动画。侧栏移动用 `0.22 × battleAnimationScale()` 秒。控制台每次只打印最近 3 条，两个入口都保留本场完整日志供代码查询。
