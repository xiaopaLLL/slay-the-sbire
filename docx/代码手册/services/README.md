# services｜设置、资源与声音

[手册目录](../README.md) · [设置弹窗](../ui/settings.md) · [资源查找](packs.md) · [音频线程](audio.md)

图形版启动时，[AppDelegate](../../../Classes/AppDelegate.cpp) 依次加载 `GameSettings`、初始化 `ResourcePackManager`、初始化 `AudioService`。三者均通过 `instance()` 访问。控制台和两套规则测试不编译这些服务。

```mermaid
flowchart TD
    UI["SettingsDialog"] -->|"修改选项"| S["GameSettings"]
    S -->|"保存与加载"| U["Cocos UserDefault"]
    UI -->|"切换包"| P["ResourcePackManager"]
    P -->|"保存包 ID"| S
    Card["CardWidget / UnitViewData"] -->|"查图"| P
    B["BattleScene / 预览按钮"] -->|"请求音效"| A["AudioService"]
    A -->|"查声音文件"| P
    A -->|"读有效音量"| S
    A --> W["Win32 MCI 或其他平台 AudioEngine"]
```

## 哪些设置会在下次启动保留

[GameSettings.h](../../../Classes/services/GameSettings.h) 暴露查询和修改接口。[实现](../../../Classes/services/GameSettings.cpp#L29)用 `UserDefault` 读写以下键，每个 setter 和 `resetToDefaults()` 都调用 `save()` 写入并 `flush()`。取不到存储实例时直接返回。冒险进度、牌组、战斗种子都没有写入这里。

| 键 | 默认值 | 在哪里使用 |
| --- | ---: | --- |
| `settings.muted` | false | 静音时两路有效音量为 0，弹窗禁用三个滑条 |
| `settings.master_volume` | 0.8 | 与各路音量相乘 |
| `settings.sfx_volume` | 0.9 | 默认有效音效音量 0.72 |
| `settings.bgm_volume` | 0.6 | 默认有效背景音乐音量 0.48。服务有接口，当前场景没有调用 `playBgm` |
| `settings.fast_animation` | false | `battleAnimationScale()` 返回 1.0，开启后返回 0.55 |
| `settings.display_stats` | false | 启动及勾选时交给 `Director::setDisplayStats` |
| `settings.texture_pack` | default | 资源包目录名。空值改为 default，启动时若找不到保存的包也会改回默认包 |

加载、修改和计算有效音量时都会将数值限制在 0–1。快速动画改变队列、棋子动作和日志面板使用的时长，未改动出牌费用、伤害、逻辑回合数，也不缩短战斗结束后的固定转场延时。

## 哪一层出了问题

| 现象 | 按顺序检查 |
| --- | --- |
| 改了设置，重新打开弹窗不一致 | 控件回调、setter、`save`、`syncControlsFromSettings`。同步时用 `notify=false` |
| 卡牌名和费用正确，插画区只有“攻击” | `Card::imagePath`、运行目录内的文件、`resolveCardImage`、精灵创建和占位分支 |
| 切换寒霜包，立绘仍然一样 | 寒霜包只含部分卡图与音效，单位资源继续用默认包。详见[文件清单](packs.md#仓库里实际有哪些文件) |
| 有牌效却没有声音 | 先确认收到 `step.resolved`，再查静音、有效音量、路径和[播放线程](audio.md)。已取消的牌不会触发音效 |
