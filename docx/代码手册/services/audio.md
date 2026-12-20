# AudioService｜从牌效到播放线程

[服务导读](README.md) · [资源查找](packs.md) · [AudioService.h](../../../Classes/services/AudioService.h) · [AudioService.cpp](../../../Classes/services/AudioService.cpp)

**声音跟随实际结算。** `BattleScene::preloadDeckSfx` 在开战时请求预加载，`resolveCard` 在收到有效的 `CardPlayStepResult` 时才请求播放。音频系统没有指向战斗状态的引用。静音、缺文件或播放失败都不影响牌效。

## 三个入口

| 调用 | 做什么 |
| --- | --- |
| [`preloadDeckSfx`](../../../Classes/scenes/BattleScene.cpp#L71) → `preloadCardSfx` | 按整局牌组 ID 计数，补上手牌里未计入的牌。单张请求 1 份，同名多张请求 2 份。预加载仍会解析路径，不检查静音 |
| [`resolveCard`](../../../Classes/scenes/BattleScene.cpp#L165) → [`playCardSfx`](../../../Classes/services/AudioService.cpp#L471) | 初始化服务，检查有效音量，再按专属与类型回退规则找文件。音量 ≤ 0.001 或无文件直接返回 `kInvalidAudioId`（−1） |
| [`playPreviewSfx`](../../../Classes/ui/SettingsDialog.cpp#L405) | 用当前样牌走相同播放入口。切换包后先调用 `uncacheAll`，再刷新预览并试听 |

普通路径接口 `preloadSfx`、`playSfx` 只处理传入的相对路径，不按卡牌类型补通用声音。`playBgm`、`stopBgm` 提供单路背景音乐能力，当前场景没有启动曲目的调用。

## Windows 为什么有另一条队列

在 Win32 构建中，[`postWinMciSfx`](../../../Classes/services/AudioService.cpp#L416) 在调用线程用 `FileUtils` 取完整路径，转为 Windows 宽字符路径，把 0–1 音量四舍五入映射到 0–1000。提交成功返回固定值 1，仅表示请求已发送，不能用来定位播放通道或证明播放器已经发声。

```mermaid
sequenceDiagram
    participant S as BattleScene
    participant A as AudioService
    participant W as WinMciWorker
    participant M as Windows MCI
    S->>A: playCardSfx(card)
    A->>A: 算音量，查文件和转换路径
    A->>W: post(PlaySfx)
    A-->>S: 提交后返回，场景继续刷新
    W->>W: 等待命令，持锁取出后释放锁
    W->>M: 查通道，必要时打开，再设音量并播放
```

- [`post`](../../../Classes/services/AudioService.cpp#L135) 用互斥锁保护 `deque<MciCommand>`，由条件变量唤醒工作线程。队列中同路径的预加载合并，保留较大的副本数。新播放请求插在首个预加载之前。插入播放请求后若队长超过 32，会删去最前一条播放请求。这里没有给所有命令设置统一的硬上限。
- [`threadMain`](../../../Classes/services/AudioService.cpp#L191) 在有命令时取出队首，离开临界区后执行。工作线程管理最多 24 个音效槽，另有 `sbire_bgm`。预加载请求数限制为 1–3，只用空槽，已打开的同路径副本计入目标。
- [`handlePlaySfx`](../../../Classes/services/AudioService.cpp#L285) 优先从头播放已打开且空闲的同路径槽。匹配槽都忙时尝试重播首个匹配槽。仍不可用则从轮转位置找空槽、非播放槽，最后才替换轮到的槽。底层使用 `mciSendStringW`，按 `mpegvideo` 类型打开。能查到扩展名不保证后端能解码。

## 退出、切包和前后台

| 操作 | Win32 分支 | 非 Win32 代码分支 |
| --- | --- | --- |
| `init` / `shutdown` | 启动工作线程，关闭时投递 `Shutdown`，线程关槽后退出，调用方 `join` 并清队列 | 使用 `cocos2d::experimental::AudioEngine`，结束时 `end` |
| `pauseAll` / `resumeAll` | 暂停正在播放的音乐和音效，恢复只处理被系统暂停的背景音乐 | 调用引擎同名函数 |
| `applySettings` | 投递背景音乐音量命令，音效在下次播放取新值 | 为正在播放或暂停的背景音乐重新设置音量 |
| `uncacheAll` | 停背景音乐，投递关槽命令 | `stopAll` 后 `uncacheAll` |

清缓存前若记录过背景音乐路径，两条分支都会按该相对路径重新解析并请求循环播放。非 Win32 一列只描述源码分支。本项目的构建验证见[构建与验证](../构建与测试.md)。
