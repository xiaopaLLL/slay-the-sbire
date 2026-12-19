# Cocos2d-x 给这个项目提供了什么

[代码手册](README.md) · [前端和后端是怎样连起来的](前后端如何连接.md) · [场景](scenes/README.md) · [控件](ui/README.md) · [设置、资源和音频](services/README.md)

**Cocos 负责让窗口持续运行、接收输入、推进动作、画出场景。游戏代码决定这些输入代表什么、状态怎样变化、下一帧应该显示哪些内容。** 例如，玩家打出「舞步」，Cocos 能把卡牌移到屏幕中央并在到达时运行一段函数。扣对方多少生命、接着抽几张牌，由项目里的 `BattleEngine` 和卡牌效果决定。

下文以项目 `369275b` 的 Windows 图形版和 [Cocos2d-x 3.17.2](https://github.com/cocos2d/cocos2d-x/releases/tag/cocos2d-x-3.17.2) 为准。项目链接指向仓库，引擎链接指向同版本上游源码，也可[在本机查找引擎](#怎样在本机找到引擎源码)。

[启动与每帧循环](#从程序入口到第一帧) · [场景树](#画面里的东西是怎么拼出来的) · [鼠标与回调](#为什么鼠标点牌会触发触摸事件) · [动作和定时器](#飞牌为什么能在动画结束时结算) · [节点寿命](#节点由谁创建和释放) · [设置和资源](#切换纹理包时谁在工作)

| 看到的功能 | Cocos 提供的类或机制 | 项目补上的逻辑 |
| --- | --- | --- |
| 窗口、帧率、页面切换 | `Application`、`GLViewImpl`、`Director`、`Scene` | [AppDelegate](../../Classes/AppDelegate.cpp#L35) 配置画面，[各场景](scenes/README.md)根据整局阶段决定去哪一页 |
| 文字、棋子、地砖、血条 | `Node`、`Label`、`Sprite`、`DrawNode`、`LayerColor` | [棋盘](../../Classes/ui/BattleBoardView.cpp#L35)、[棋子](../../Classes/ui/UnitWidget.cpp#L52)、[血条](../../Classes/ui/Bar.cpp#L26)决定内容、位置和比例 |
| 主菜单、手牌、选敌 | `Menu`、`MenuItemLabel`、`EventDispatcher`、触摸和鼠标监听器 | [选择角色](../../Classes/scenes/MainMenuScene.cpp#L84)、[选牌](../../Classes/ui/CardWidget.cpp#L189)、[命中敌人](../../Classes/ui/BattleBoardView.cpp#L224) |
| 排队、飞牌、延迟转场 | `ActionManager`、`Scheduler`、`Sequence`、`Spawn`、`CallFunc` | [QueueView](../../Classes/ui/QueueView.cpp#L97) 编排动作，[BattleScene](../../Classes/scenes/BattleScene.cpp#L148) 选择结算时机 |
| 对象创建、持有与释放 | `Ref`、`autorelease`、父子节点关系 | [HandView](../../Classes/ui/HandView.cpp#L84) 把同一个控件转交给队列 |
| 插画、音效、用户偏好 | `FileUtils`、`TextureCache`、`UserDefault`，以及部分平台的 `AudioEngine` | [资源包选择和回退](../../Classes/services/ResourcePackManager.cpp#L183)、[平台音频分支](../../Classes/services/AudioService.cpp#L471)、[设置项和默认值](../../Classes/services/GameSettings.cpp#L29) |

读源码时可以先看命名空间。`cocos2d::` 指向引擎，`sbire::` 多见于规则和整局对象，`sbireui::` 用于项目控件与服务。遇到 `USING_NS_CC` 或 `using namespace cocos2d`，后面的 `Node`、`Scene` 等就省略了引擎前缀。`BattleScene` 这样的类由项目定义，继承关系写在[头文件](../../Classes/scenes/BattleScene.h#L21)里。

## 从程序入口到第一帧

[Win32 入口](../../proj.win32/main.cpp#L49)只有两行关键代码。

```cpp
AppDelegate app;
return Application::getInstance()->run();
```

为什么第二行能回到项目的 `AppDelegate`？这个类[继承了 `cocos2d::Application`](../../Classes/AppDelegate.h#L5)。创建 `app` 会先运行[基类构造函数](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/platform/win32/CCApplication-win32.cpp#L47)，把当前对象登记为共享应用。接下来 [`Application::run`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/platform/win32/CCApplication-win32.cpp#L63) 通过虚函数调用项目覆盖的 `initGLContextAttrs` 和 `applicationDidFinishLaunching`。在 C++ 中，这种由基类流程调用派生类实现的机制就是虚函数的动态分派。

```mermaid
flowchart TD
    Entry["项目 · Win32 入口创建 AppDelegate"] --> Run["Cocos · Application::run"]
    Run --> Launch["项目 · 配置窗口、服务与主菜单"]
    Launch --> Start["Cocos · runWithScene 登记首个场景"]
    Start --> Loop["Cocos · Director::mainLoop"]
    Loop --> Tick["计算时间差、处理输入、更新调度器与动作"]
    Tick --> Scene["有待切换场景时执行切换"]
    Scene --> Draw["遍历场景树、渲染、交换缓冲区"]
    Draw --> Pool["清理本帧自动释放池"]
    Pool -->|"窗口仍开着，下一帧"| Loop
    Tick -.->|"监听器或动作回调"| Game["项目 · 处理选择、调用规则、更新控件"]
    Game -.->|"可能请求换页"| Scene
    classDef project fill:#eaf2ff,stroke:#456796,color:#172739
    class Entry,Launch,Game project
```

图中是正常运行的一帧，省略了暂停和退出分支。注意三件事。

1. **画面尺寸和速度由项目设定。** [启动代码](../../Classes/AppDelegate.cpp#L35)创建或复用窗口，依次加载设置、资源包和音频，设定 1280 × 720 设计分辨率、`SHOW_ALL` 和 1/120 秒目标帧间隔，再提交主菜单。目标间隔不保证实际达到 120 FPS。[`SHOW_ALL`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/platform/CCGLView.cpp#L144) 取宽高缩放比中较小的值，居中保留整个画面。以假设的 1024 × 768 显示区域为例，比例是 0.8，内容区为 1024 × 576，上下各余 96 像素。
2. **主循环在引擎里。** [Win32 循环](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/platform/win32/CCApplication-win32.cpp#L105)按间隔进入 [`Director::mainLoop`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/base/CCDirector.cpp#L1461)。[`drawScene`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/base/CCDirector.cpp#L252) 处理输入、在未暂停时更新调度器、切换场景并绘制。`BattleScene` 没有逐帧轮询战况的 `update`，输入与动作回调会在需要时调用 [`refresh`](../../Classes/scenes/BattleScene.cpp#L184)。
3. **创建页面与显示页面分两步。** 在[地图进入战斗](../../Classes/scenes/MapScene.cpp#L274)时，C++ 先求值 `BattleScene::createScene()`，新场景此时已执行 `init`。再调用 [`replaceScene`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/base/CCDirector.cpp#L859) 登记待切换页。普通切换由 [`setNextScene`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/base/CCDirector.cpp#L1160) 让旧页退出、清理，再让新页进入。因此打断点时，可能先命中 `BattleScene::init`，后命中 [`MapScene::onExit`](../../Classes/scenes/MapScene.cpp#L228)。

[桌面窗口最小化和还原](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/platform/desktop/CCGLViewImpl-desktop.cpp#L934)还会触发应用生命周期回调。项目的 [`AppDelegate`](../../Classes/AppDelegate.cpp#L60) 在这里停止或重启动画，并通知音频服务暂停或恢复。窗口焦点变化另有事件。

## 画面里的东西是怎么拼出来的

![灰烬舞者与灰蛾的战斗。棋盘位于中间，手牌在底部，右侧日志展开](../../docs/images/gameplay/dancer-turn-1.png)

从 [`BattleScene::buildUI`](../../Classes/scenes/BattleScene.cpp#L45) 往下读，每个 `addChild` 都在构建场景树。括号内为同一父节点下的局部绘制顺序，以下省略背景和部分子节点。

```text
BattleScene
├── BattleBoardView (5)   棋盘、棋子、单位信息条
├── BattleHUD (15)        顶部玩家信息、底部操作区
│   └── HandView (1)      手牌里的 CardWidget
├── QueueView (35)        等待和飞行中的 CardWidget
└── BattleLogView (50)    展开按钮、遮罩、日志面板
```

`HandView` 的 1 和棋盘的 5 属于不同父节点，不能直接比大小。按本项目的普通二维绘制顺序，先画棋盘，再画包含手牌的 HUD，最后画队列和日志。即使[选中手牌升到 100](../../Classes/ui/HandView.cpp#L80)，它仍处在手牌分支里，日志依然能遮住它。对应引擎的 [`Scene::render`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/2d/CCScene.cpp#L207) 和 [`Node::visit`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/2d/CCNode.cpp#L1247)。

- 地面的菱形网格来自项目用 [`DrawNode` 画的背景](../../Classes/ui/BattleBoardView.cpp#L35)。角色是[底座、阴影、立绘和信息条](../../Classes/ui/UnitWidget.cpp#L52)拼成的节点。格线没有参与战斗寻路或伤害计算。
- [`Theme.h`](../../Classes/ui/Theme.h#L25) 把 `Label`、`MenuItemLabel` 和 `LayerColor` 封装成统一的文字、按钮和面板。中文字体、颜色和文字宽度由项目设置。
- [`Bar`](../../Classes/ui/Bar.cpp#L48) 用两个色块做血条。以灰蛾剩余 19/26 生命为例，[信息条](../../Classes/ui/UnitInfoBar.cpp#L63)算出比例，`Bar` 把填充层横向缩到约 73%。Cocos 只需要知道色块的缩放值。

## 为什么鼠标点牌会触发触摸事件

桌面窗口使用 GLFW 接收鼠标操作。[`GLViewImpl::onGLFWMouseCallBack`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/platform/desktop/CCGLViewImpl-desktop.cpp#L727) 把视口内的左键按下和随后松开转交给 `handleTouchesBegin` 和 `handleTouchesEnd`。经过 [`GLView`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/platform/CCGLView.cpp#L296) 处理坐标后，[事件分发器](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/base/CCEventDispatcher.cpp#L954)把触点交给监听器。因此，Windows 版也会走 `EventListenerTouchOneByOne`。

以[手牌的触摸监听器](../../Classes/ui/CardWidget.cpp#L189)为例，先弄清三件事。

1. **谁接收这次触摸？** `onTouchBegan` 先检查能否出牌、是否有父节点，再把触点[转到父节点的坐标系](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/2d/CCNode.cpp#L1892)。`getBoundingBox()` 也使用父节点坐标，这样才能比较。命中后返回 `true`，表示愿意继续接收这次触摸的后续事件。
2. **其他控件还会收到吗？** `setSwallowTouches(true)` 配合按下时返回的 `true`，会让[分发器停止向后传递该触点](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/base/CCEventDispatcher.cpp#L1057)。[日志遮罩](../../Classes/ui/BattleLogView.cpp#L72)就用这个办法拦住下面的手牌。单纯把面板画在最上层，不能代替输入拦截。
3. **松手后谁决定选牌？** 控件执行 `onClick_()`，[手牌容器](../../Classes/ui/HandView.cpp#L71)补上具体的 `const Card*`，[场景绑定的回调](../../Classes/scenes/BattleScene.cpp#L63)进入 `selectCard`。这时只选中或取消。再点敌人或确认按钮才提交出牌，详见[一次点击怎样变成出牌请求](前后端如何连接.md#一次点击怎样变成出牌请求)。

同一套输入机制下，项目可以写出不同的松手规则。

| 操作 | 项目怎样判断 |
| --- | --- |
| [按下手牌后移出牌面再松开](../../Classes/ui/CardWidget.cpp#L203) | 如果正常收到 `onTouchEnded` 且回调仍在，控件仍会调用回调。松手时没有再测边界。收到 `onTouchCancelled` 则只复位外观 |
| [按下棋子后移开再松开](../../Classes/ui/BattleBoardView.cpp#L252) | 松手时重新命中测试。只有和按下时同一枚棋子才上报 ID。单纯悬停由另一个鼠标监听器处理 |
| [点主菜单按钮](../../Classes/scenes/MainMenuScene.cpp#L49) | 引擎 [`Menu`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/2d/CCMenu.cpp#L283) 激活选中项，[`MenuItem::activate`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/2d/CCMenuItem.cpp#L100) 调用回调。[`CC_CALLBACK_1`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/base/ccMacros.h#L341) 用 `std::bind` 绑定对象和成员函数，留出一个参数接收发送者 |
| [滚轮看地图](../../Classes/scenes/MapScene.cpp#L214)或[按 Esc 关闭设置](../../Classes/ui/SettingsDialog.cpp#L124) | 分别使用鼠标和键盘事件。滚动步长、上下限和关闭逻辑都在项目中 |

## 飞牌为什么能在动画结束时结算

把两个文件里的代码放在一起读。上面一行来自 [`BattleScene::processQueue`](../../Classes/scenes/BattleScene.cpp#L153)，下面一行来自 [`QueueView::playEnter`](../../Classes/ui/QueueView.cpp#L108)。

```cpp
queue_->playEnter(*front, [this]() { resolveCard(); });

active_->runAction(Sequence::create(enter, CallFunc::create(done), nullptr));
```

上面的 lambda 传进 `playEnter` 后，参数名叫 `done`。下面的 `CallFunc::create(done)` 将这段函数包装成动作。`runAction` 把动作登记到管理器就返回，主线程还能继续绘制画面、接收点击。

```mermaid
sequenceDiagram
    participant S as BattleScene
    participant Q as QueueView
    participant A as Cocos 动作系统
    participant E as BattleEngine
    S->>Q: playEnter，传入 resolveCard 回调
    Q->>A: 登记飞入动作与 CallFunc
    loop 后续帧逐步推进
        A->>A: 更新坐标、缩放和透明度
    end
    A->>S: 飞入到终点，CallFunc 调用 done
    S->>E: resolveNextCard
    E-->>S: 本次结算结果
    alt 本场继续
        S->>Q: 刷新后播放飞出
        Q->>A: 登记飞出动作与回调
        A->>Q: 移除活动牌，复位标记
        Q->>S: processQueue 继续处理
    else 已分胜负且写回成功
        S->>Q: 清空显示队列
        S->>A: scheduleOnce 安排离场
    end
```

- **谁让时间往前走？** [`Director`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/base/CCDirector.cpp#L132) 把动作管理器注册给 [`Scheduler`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/base/CCScheduler.cpp#L823)。[`Node::runAction`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/2d/CCNode.cpp#L1456) 指定动作及其目标。[`ActionManager::update`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/2d/CCActionManager.cpp#L440) 每帧把时间差 `dt` 传给动作。
- **哪些同时做，哪些排先后？** [`Spawn`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/2d/CCActionInterval.cpp#L824) 同时推进移动、缩放和透明度。`EaseCubicActionOut` 让移动在靠近终点时减速。[`Sequence`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/2d/CCActionInterval.cpp#L353) 让飞入先完成，随后 [`CallFunc`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/2d/CCActionInstant.cpp#L415) 执行回调。真正弹出队首、执行牌效的是项目的 [`BattleEngine::resolveNextCard`](../../Classes/core/BattleEngine.cpp#L119)。
- **快速战斗改了什么？** [队列动画](../../Classes/ui/QueueView.cpp#L22)的飞入和飞出各设为 0.20 秒，开启后各乘 [0.55](../../Classes/services/GameSettings.cpp#L117)，即各约 0.11 秒。修改的是指定动作的时长，伤害数值、结算次序和全局帧间隔保持不变。
- **为何有时看不到飞出？** [`resolveCard`](../../Classes/scenes/BattleScene.cpp#L165) 发现战斗结束并成功写回后会直接清理队列。普通情况下才会[飞出、释放活动位、继续下一张](../../Classes/ui/QueueView.cpp#L111)。

### 等动作完成和等一段时间

下一步需要等到卡牌到达目标位置时，用 `Sequence` 接 `CallFunc`。只需推迟执行时，项目用 [`scheduleOnce`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/2d/CCNode.cpp#L1605)。这两种写法都由引擎推进，无须阻塞当前线程。

- [战斗结束](../../Classes/scenes/BattleScene.cpp#L219)先显示提示，胜利等 0.9 秒，失败等 1.0 秒，再执行 `leaveBattle`。这些固定延迟不乘快速动画系数。[返回主菜单](../../Classes/scenes/BattleScene.cpp#L234)会按相同的键 `"leaveBattle"` 取消定时器。
- [奖励卡的回调](../../Classes/scenes/RewardScene.cpp#L58)先按值保存候选 ID，再以 0 秒延迟安排 `chooseCard(id)`。它交给调度器以后执行，当前点击回调可以先返回。

## 节点由谁创建和释放

初读时容易把「一张牌」和「画出这张牌的控件」当成一个对象。二者有独立的生命周期。

| 对象 | 持有方式 | 什么时候会变化 |
| --- | --- | --- |
| 规则里的 `Card` | 比如 [`CardPlayEntry::card`](../../Classes/core/CardPlayQueue.h#L15) 使用 `std::shared_ptr<Card>` | 离开手牌后仍可由队列持有，之后还能流入其他牌堆 |
| 本场的 `BattleEngine` | [`GameSession`](../../Classes/run/GameSession.h#L81) 的 `std::unique_ptr` | 替换或清空这场战斗时释放。场景只借用它 |
| 屏幕上的 `CardWidget` | Cocos 父节点持有。[`QueueView::cards_`](../../Classes/ui/QueueView.h#L27) 保存裸指针供查找 | 从手牌移到队列，飞出后移除。移除控件不会删除规则里的牌 |

[`CREATE_FUNC(BattleScene)`](../../Classes/scenes/BattleScene.h#L25) 是[引擎宏](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/platform/CCPlatformMacros.h#L42)，为类生成静态 `create()`。它分配对象、调用 `init()`，成功时登记 `autorelease()`，失败就清理并返回空指针。`CardWidget` 要传入牌和回调，所以[项目手写了带参数的工厂](../../Classes/ui/CardWidget.cpp#L76)，沿用同样的流程。

[`Ref`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/base/CCRef.cpp#L46) 创建时引用计数为 1。`retain` 增加一次持有，`release` 减少一次，降到 0 时销毁。`autorelease` 只是登记将来的一次 `release`。正常帧在 [`mainLoop` 末尾](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/base/CCDirector.cpp#L1478)清理[自动释放池](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/base/CCAutoreleasePool.cpp#L64)。已经通过 `addChild` 挂好的节点仍能活着，因为[父节点把子节点放进容器](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/2d/CCNode.cpp#L1165)时，[容器会调用 `retain`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/base/CCVector.h#L332)。

### 一张手牌换父节点的过程

读 [`HandView::takeSelected`](../../Classes/ui/HandView.cpp#L84) 和 [`QueueView::enqueue`](../../Classes/ui/QueueView.cpp#L58) 时，可以只记这次交接中发生的增减。其他临时引用可能同时存在。

| 顺序 | 操作 | 这一笔引用的变化 |
| --- | --- | --- |
| 1 | 从 `widgets_` 删除查找记录，清空 `selected_` | 裸指针表不改变引用计数 |
| 2 | `widget->retain()` | 临时 +1，保证在脱离手牌时对象仍然存活 |
| 3 | `widget->removeFromParent()` | 旧父节点放弃持有，−1 |
| 4 | `widget->autorelease()`，清掉旧点击回调和选中样式 | 登记稍后 −1，此刻仍能使用 |
| 5 | 队列移除该控件的事件监听器，再 `addChild(widget)` | 新父节点 +1，半透明飞牌不再拦截点击 |
| 6 | 引擎清理自动释放池 | 兑现第 4 步的 −1，与第 2 步抵消，队列仍持有控件 |

另一个容易忽略的地方是 [`removeFromParent()`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/2d/CCNode.cpp#L1022) 默认会触发清理。[`Node::cleanup`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/2d/CCNode.cpp#L202) 会停止动作并取消定时回调。因此调试「飞入后没有结算」时，除了检查规则队列，也要看活动控件有没有提前被移除或调用 `stopAllActions()`。

## 切换纹理包时谁在工作

对照[默认包截图](../../docs/images/gameplay/settings-default.png)和[寒霜包截图](../../docs/images/gameplay/settings-frost.png)。同一张「斩击」的剑光从橙色变成蓝色，费用仍为 1，基础伤害仍为 6。可以沿着三条路径查代码。

### 插画怎样从文件变成屏幕上的图

1. [设置面板](../../Classes/ui/SettingsDialog.cpp#L373)计算新包索引。[`setActivePack`](../../Classes/services/ResourcePackManager.cpp#L169) 切换包 ID，清空项目里的图片、声音路径缓存并保存选择。设置面板接着通知音频服务清理缓存，[重建卡牌预览](../../Classes/ui/SettingsDialog.cpp#L338)，移除预览牌的点击监听。
2. [卡牌工厂](../../Classes/core/CardFactory.cpp#L33)给出卡牌定义和资源相对路径。[资源包管理器](../../Classes/services/ResourcePackManager.cpp#L183)先查当前非默认包，找不到再查默认包，最后尝试原相对路径。例子里的两个文件是[寒霜斩击](../../Resources/packs/frost/images/cards/strike.png)和[默认斩击](../../Resources/packs/default/images/cards/strike.png)。
3. 项目通过 [`FileUtils::isFileExist`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/platform/CCFileUtils.cpp#L1130) 检查文件。[`CardWidget`](../../Classes/ui/CardWidget.cpp#L138) 拿到路径后调用 [`Sprite::create`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/2d/CCSprite.cpp#L71)，引擎在 [`initWithFile`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/2d/CCSprite.cpp#L179) 中向纹理缓存请求图片。找不到路径或创建失败时，控件改画牌的类型文字。看到「攻击」「技能」占位时，先查路径，再查图片能否加载。
4. 换包时清掉的 `imageCache_` 保存的是路径。Cocos 的 `TextureCache` 管理的是纹理。排查旧图时，先看最终路径是否变了，再确认是否重建了精灵。

### 设置怎样保存

[滑块](../../Classes/ui/SliderWidget.cpp#L23)和[复选框](../../Classes/ui/CheckBoxWidget.cpp#L17)由项目组合绘图节点和事件监听器实现。修改值会调用 [`GameSettings` 的 setter](../../Classes/services/GameSettings.cpp#L84) 并保存。[显示性能统计](../../Classes/ui/SettingsDialog.cpp#L220)还会立即调用 `Director::setDisplayStats`，由引擎绘制统计信息。

项目把静音、三项音量、快速动画、性能统计、纹理包 ID [写入 `UserDefault`](../../Classes/services/GameSettings.cpp#L48)，[下次启动时读取](../../Classes/services/GameSettings.cpp#L29)。当前 Win32 引擎实现把 `UserDefault.xml` 放在[可写目录](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/base/CCUserDefault.cpp#L478)。[设置键值的过程会写文件](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/base/CCUserDefault.cpp#L152)，这个版本的 [`flush()`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/base/CCUserDefault.cpp#L518) 函数体为空。这里保存的是偏好，没有保存地图、牌组或战斗进度。

### 谁在播放音效

[`AudioService::playCardSfx`](../../Classes/services/AudioService.cpp#L471) 先计算有效音量，音量足够时再[选择音效文件](../../Classes/services/ResourcePackManager.cpp#L249)，再按编译平台分流。

| 平台 | 实际调用 |
| --- | --- |
| Windows | [`postWinMciSfx`](../../Classes/services/AudioService.cpp#L416) 调用 Cocos 的 [`FileUtils::fullPathForFilename`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/platform/CCFileUtils.cpp#L817) 求完整路径，再由项目的 [MCI 工作线程](../../Classes/services/AudioService.cpp#L127)处理播放命令，构建时链接 [`winmm`](../../CMakeLists.txt#L220) |
| 非 Windows 条件分支 | [`CocosAudioEngine`](../../Classes/services/AudioService.cpp#L438) 是 `cocos2d::experimental::AudioEngine` 的别名，调用引擎的 [`play2d`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/audio/include/AudioEngine.h#L134)。这里依据源码说明分支，未做跨平台运行验证 |

## 怎样在本机找到引擎源码

[项目 CMake](../../CMakeLists.txt#L9) 通过 `COCOS2D_X_ROOT` 找到外部引擎目录，加载 `CocosBuildSet`，用 `add_subdirectory` 加入引擎核心。3.17.2 分支把[游戏程序链接到 `cocos2d`](../../CMakeLists.txt#L205)，并调用[引擎的构建辅助函数](../../CMakeLists.txt#L236)复制 DLL 和资源。[Win32 的资源文件实现](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/platform/win32/CCFileUtils-win32.cpp#L106)会使用 `Resources/`，所以分发图形版时要一起保留资源目录。

在仓库根目录打开 PowerShell，`$build` 换成[配置游戏](../../README.md#构建与启动)时 `-B` 指向的目录。以下命令只读已有的 CMake 缓存和源码。

```powershell
$build = 'build/local'
$entry = Select-String -LiteralPath "$build/CMakeCache.txt" -Pattern '^COCOS2D_X_ROOT:PATH='
$root = $entry.Line -replace '^COCOS2D_X_ROOT:PATH=', ''
$root
Select-String -LiteralPath "$root/cocos/cocos2d.h" -Pattern '^#define COCOS2D_VERSION'
Select-String -LiteralPath "$root/cocos/base/CCDirector.cpp" -Pattern 'void Director::drawScene\('
```

本次查到的版本宏为 [`0x00031702`](https://github.com/cocos2d/cocos2d-x/blob/cocos2d-x-3.17.2/cocos/cocos2d.h#L34)。如果本机行号不同，用函数名定位。调试一次点击时，从 `CardWidget` 为 `onTouchEnded` 注册的 [lambda](../../Classes/ui/CardWidget.cpp#L203) 看调用栈可以追到事件分发器。调试一次飞入时，在 [`BattleScene::resolveCard`](../../Classes/scenes/BattleScene.cpp#L165) 停下，可以顺着调用栈回看 `CallFunc` 和动作管理器。

[回到前后端调用链](前后端如何连接.md) · [看七个场景如何切换](scenes/README.md) · [查资源包约定](services/packs.md) · [查音频实现](services/audio.md)
