# 设置弹窗与输入控件

[UI 导读](README.md) · [设置默认值](../services/README.md) · [资源包切换](../services/packs.md) · [音频服务](../services/audio.md)

[`MainMenuScene::onSettings`](../../../Classes/scenes/MainMenuScene.cpp#L92) 将 `settingsOpen_` 置为真，把 [SettingsDialog](../../../Classes/ui/SettingsDialog.cpp#L43) 加为主菜单上层子节点，并传入关闭后复位标记的回调。灰色遮罩吞掉触摸，主菜单的按钮处理程序也检查 `settingsOpen_`。弹窗创建失败时会把标记恢复。

## 控件怎样把值交给设置

| 操作 | 控件做什么 | 后续通知 |
| --- | --- | --- |
| 拖音量条 | [SliderWidget](../../../Classes/ui/SliderWidget.cpp#L72) 将局部横坐标除以轨道宽度，限制到 0–1，刷新填充和滑块 | 按下与移动触发 `onChanged`，松开才触发 `onReleased`，取消拖动不试听。主音量和音效音量有松开试听 |
| 勾选静音 | [CheckBoxWidget](../../../Classes/ui/CheckBoxWidget.cpp#L66) 先检查触摸范围，松开仍在容差范围内才切换 | 保存静音、应用音频设置，再同步三个滑块的启用状态 |
| 切换快速动画或性能统计 | `setChecked(..., true)` 调用回调 | 前者改变战斗动画时长系数，后者立即调用 `Director::setDisplayStats` |
| 切换资源包 | [`shiftPack`](../../../Classes/ui/SettingsDialog.cpp#L373) 根据当前包下标循环前进或后退，只有一个包时返回 | 设置成功后清音频缓存、重建卡牌预览并试听 |

`syncControlsFromSettings` 回填控件时将 `notify` 设为 `false`，避免回填触发新一轮保存与试听。音量百分比用 `lround(value × 100)` 显示。每次 setter 都立即保存，因此关闭不会撤销拖动。

## 预览、恢复默认和关闭

- 打开时 `refreshPacks` 重扫包列表。预览固定轮播 8 张牌，`nextPreviewCard` 更换预览，`playPreviewSfx` 重新造当前样牌并请求音效。预览卡的触摸监听被移除。这里不会遍历全部 25 张牌。
- [`resetDefaults`](../../../Classes/ui/SettingsDialog.cpp#L415) 重置并保存设置，选回默认包，清音频缓存、应用音频与性能统计，再同步控件和预览。
- 关闭按钮和 Esc 都走 [`close`](../../../Classes/ui/SettingsDialog.cpp#L425)。`closing_` 防止重复执行。先 `retain` 保活，移出关闭回调并从父节点移除自身，通知主菜单后再 `autorelease`。若关闭后无法再次开始游戏，优先检查回调有没有复位 `settingsOpen_`。
