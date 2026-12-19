# ResourcePackManager 怎样找到文件

[服务导读](README.md) · [新建资源包](../../../Resources/packs/README.md) · [接口](../../../Classes/services/ResourcePackManager.h) · [实现](../../../Classes/services/ResourcePackManager.cpp)

## 从目录到可选列表

[`refreshPacks`](../../../Classes/services/ResourcePackManager.cpp#L84) 清包列表和两张路径缓存，先登记 `default`。它从 Cocos `FileUtils` 解析的 `packs`、默认包元数据的上级目录以及各搜索路径下的 `packs` 收集目录。非点号开头的直接子目录按目录名去重，默认包固定排首位，其余排序。

`readPackMeta` 读取可选的 UTF-8 `pack.txt`，剥掉文件头 BOM、去首尾空白、跳过空行与 `#` 注释。按首个等号拆分，使用非空的 `name` 和 `description`。显示名可以中文，实际保存和查找用目录 ID。

启动时 `init` 验证上次保存的包，找不到就保存 `default`。打开设置时重扫列表。`setActivePack` 遇到不存在或已选中的 ID 返回 `false`，切换成功则清图像和声音路径缓存并保存 ID。弹窗随后通知音频服务清播放缓存。

## 查找顺序决定哪张图生效

[`resolveImage`](../../../Classes/services/ResourcePackManager.cpp#L183) 与 [`resolveSound`](../../../Classes/services/ResourcePackManager.cpp#L212) 先去掉开头的斜杠，按清理后的相对路径查各自缓存。未缓存时逐步尝试。

1. 当前包若非默认包，先在当前包内试完整路径，再用同一文件名替换扩展名。图片依次尝试 `.png`、`.jpg`、`.jpeg`，声音依次尝试 `.mp3`、`.wav`、`.ogg`，跳过已试的原路径。
2. 在 `default` 包内重复同一流程。
3. 用 Cocos 搜索路径直接查原相对路径，这一步不换扩展名。
4. 缓存命中路径或空串。开发中补文件后可重新打开设置重扫，已有精灵还需重建才会更新。

外层接口在一次完整查找失败后才尝试备用文件。比如自定义包只有 `default_attack.mp3`，而默认包有 `strike.mp3`，斩击仍优先用默认包里的专属音效。

| 对象 | 第一条相对路径 | 专属文件找不到后 |
| --- | --- | --- |
| 卡牌插画 | `images/cards/<卡牌 ID>.png` | [CardWidget](../../../Classes/ui/CardWidget.cpp#L138) 显示卡牌类型文字 |
| 卡牌音效 | `audio/cards/<卡牌 ID>.mp3` | 按类型重新查 `default_attack.mp3`、`default_skill.mp3` 或 `default_power.mp3`，都失败则跳过 |
| 角色立绘 | `images/characters/<resourceKey>.png` | 查 `images/characters/default.png`，仍无法创建时用名称 |
| 敌人立绘 | `images/enemies/<templateId>.png` | 查 `images/enemies/default.png`，仍无法创建时用名称 |
| 棋子底座 | `images/pieces/base_ally.png` 或 `base_enemy.png` | [UnitWidget](../../../Classes/ui/UnitWidget.cpp#L52) 仍绘制阴影和高亮圈，跳过底座贴图 |

## 仓库里实际有哪些文件

[default](../../../Resources/packs/default) 和 [frost](../../../Resources/packs/frost) 各有 **13 张专属卡图、13 个同名音效和 3 个类型通用音效**。默认包另有两种底座、守灯人与默认角色立绘、灰烬狼/腐化藤蔓/余烬骑士与默认敌人立绘。寒霜包会沿用默认包的单位和底座资源。

以下 12 种牌在两个包中均无专属图和声音。规则、名称、费用和描述都由 [CardFactory](../data/卡牌card模块.md#具体卡牌) 提供，缺专属素材仍可结算。

| 角色 | 使用类型占位与通用音效的牌 |
| --- | --- |
| 守灯人 | 盾击、锻护、灯焰迸发、最后灯火、复燃、灰烬壁垒 |
| 灰烬舞者 | 星火、虚步、连斩、舞步、返场、终舞 |

设置页预览样本均来自已配图的牌。要验证缺图分支，可从灰烬舞者的起手牌看「星火」或「虚步」。要验证回退优先级，看 `resolveCardSound` 返回的路径，再看播放端能否打开。文件名匹配和设备成功解码是两项独立检查。
