# 纹理包与音效文件

[游戏设置与预览图](../../docs/16-图形界面操作说明.md#游戏设置与纹理预览) · [资源查找源码导读](../../docx/代码手册/services/packs.md) · [声音播放](../../docx/代码手册/services/audio.md)

`Resources/packs/` 的直接子目录名就是包 ID。`default` 提供基础资源，`frost` 演示怎样只替换部分卡图与音效。两包各有 13 张专属卡图、13 个专属牌音效和 3 个通用音效。其余 12 种牌的效果与费用照常生效，[文件覆盖清单](../../docx/代码手册/services/packs.md#仓库里实际有哪些文件)列出了它们。

## 添加一个只替换斩击的新包

在 `Resources/packs/` 下创建自己的目录，只放需要覆盖的文件。例如下列示例使用 `my_pack` 作为包 ID。

```text
my_pack/
  pack.txt
  images/cards/strike.png
  audio/cards/strike.mp3
```

`pack.txt` 使用 UTF-8。每行一个字段，以 `#` 开头的行为注释。显示名称可以使用中文。

```text
name=我的纹理包
description=只替换斩击的插画和音效
```

把资源同步到当前运行程序同级的 `Resources/packs/`。启动应用或重新打开「游戏设置」会扫描目录。切到新包，检查预览下方的包 ID、斩击插画和试听效果。切换资源包只影响显示和声音。

## 支持哪些路径

| 相对包目录的路径 | 使用的标识 |
| --- | --- |
| `images/cards/<id>.png` | [卡牌 ID](../../docx/代码手册/data/卡牌card模块.md#具体卡牌)，例如 `strike` |
| `images/characters/<resourceKey>.png` | 角色资源键，例如 `lantern_keeper` 或 `ash_dancer` |
| `images/enemies/<templateId>.png` | [敌人模板 ID](../../docx/代码手册/data/enemy.md)，例如 `ash_moth`。`enemy_0` 只在一场战斗内有效 |
| `images/pieces/base_ally.png`、`images/pieces/base_enemy.png` | 两个阵营的棋子底座 |
| `audio/cards/<id>.mp3` | 单卡专属音效 |
| `audio/cards/default_attack.mp3`、`default_skill.mp3`、`default_power.mp3` | 同目录下的攻击、技能、能力牌通用音效 |

## 缺文件时怎样处理

1. [ResourcePackManager](../../Classes/services/ResourcePackManager.cpp) 先查当前包，再查默认包。每个包内先试原路径，再试相同主文件名的其他扩展名。图片候选为 `.png`、`.jpg`、`.jpeg`，音频候选为 `.mp3`、`.wav`、`.ogg`。最后在引擎搜索路径中只试原相对路径。
2. 专属音效查找失败，再按类型查通用音效。因此默认包有 `strike.mp3` 时，只替换 `default_attack.mp3` 不会改变斩击的声音。Windows 使用 MCI，查到扩展名不能保证设备可解码。随包音效以 MP3 为主。
3. 找不到卡图或无法创建精灵时，卡面显示类型文字。角色和敌人立绘会尝试相应子目录中的 `default.png`，还是失败就显示名称。缺底座贴图时仍有阴影和高亮。
4. 缓存也会记录未找到的结果。补好文件后重新打开设置刷新路径，已创建的精灵需重建。若画面未变化，核对正在运行的 exe 目录、实际文件名和包 ID。
