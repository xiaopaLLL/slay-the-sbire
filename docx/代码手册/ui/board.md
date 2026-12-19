# 棋盘、选敌和状态反馈

[UI 导读](README.md) · [出牌回调](../scenes/battle-scene.md) · [敌人意图](../data/enemy.md) · [立绘路径](../services/packs.md)

## 从规则对象到棋子

[`makeUnitViews`](../../../Classes/ui/UnitViewData.cpp) 生成 [UnitViewData](../../../Classes/ui/UnitViewData.h) 值列表，玩家在前，接着按战斗顺序加入所有非空敌人，包括倒下的敌人。每项复制实例 ID、阵营、姓名、生命、护盾、毒、力量和存活标记，并解析底座与立绘。敌人还带 `isBoss`、意图类型和按当前力量生成的预览文字。

[`BattleBoardView::refresh`](../../../Classes/ui/BattleBoardView.cpp#L113) 在数量变化时拆掉已有棋子并清空悬停和按压指针。数量相同时按下标复用，所以同一场中应保持单位顺序。单个单位在己方行居中，多个同阵营单位分布在宽度 35% 至 65% 之间。己方和敌方在不同高度。菱形网格由 `DrawNode` 绘制，战斗规则没有格子移动或距离判定。

[UnitWidget](../../../Classes/ui/UnitWidget.cpp) 使用不同节点承载主体位移、立绘变色和底座光圈。立绘加载失败时再尝试默认立绘，仍失败则显示名称。玩家信息条在下方，敌人在上方。[UnitInfoBar](../../../Classes/ui/UnitInfoBar.cpp#L63) 更新生命条、状态与意图，过宽的意图文字会缩小。玩家力量可从这里查看，顶栏只列护盾和中毒。

## 选中敌人的判定

1. 场景在选中可用单敌牌时调用 `setEnemyTargeting(true)`。没有进入选敌模式也能悬停，只有进入选敌模式后才接受目标点击。
2. [棋盘监听器](../../../Classes/ui/BattleBoardView.cpp#L232) 把触摸转到棋盘局部坐标。`hitTest` 跳过己方，`UnitWidget::containsPoint` 跳过死者，检查底座和立绘区域，并补偿攻击时主体的位移。头顶信息条不在该矩形里。
3. 按下记录 `pressed_`，移动更新 `hovered_`。松开仍命中原棋子才触发 `onEnemyClick(piece->id())`。取消触摸或退出选敌会清掉按压状态。最终由引擎再次校验敌人存活。
4. 引擎出队时还可能改选。[`playPlayerAction`](../../../Classes/ui/BattleBoardView.cpp#L166) 对单敌目标按**实际返回的实例 ID** 找棋子。自身牌播放翻转。控件保留 `AllEnemies` 的表现分支，当前连击由引擎直接处理，牌库没有用此目标类型的牌。

## 为什么一次刷新只看到一种受击反馈

[`playStateChanges`](../../../Classes/ui/UnitWidget.cpp#L143) 比较前后两份数据。旧状态已死亡直接退出。其余情况按下表从上到下选第一个成立的分支。

| 条件 | 反馈 |
| --- | --- |
| 刚倒下 | 停止原动画、取消高亮、倾倒并变暗 |
| 生命下降，或敌方护盾减少 | 闪红并震动 |
| 毒增加 | 闪绿色 |
| 护盾增加 | 闪蓝色 |
| 生命增加或力量增加 | 强化反馈 |

「毒刃」可以同时扣血并施毒，本次刷新优先播放受击反馈，信息条仍会更新毒层。敌方出招由 `playIntent` 将攻击、攻防和施毒映射为向玩家移动，其余走翻转。多名敌人动作可以同时播放，[规则结算](../core/battle-engine.md#结束回合与胜负分支)仍然按顺序执行。

[EnemyWidget](../../../Classes/ui/EnemyWidget.cpp) 是早期矩形敌人面板，仍在图形目标的编译清单里。当前 `BattleScene::buildUI` 创建的是 `BattleBoardView`，实际选敌和立绘改动要从这条调用链查起。
