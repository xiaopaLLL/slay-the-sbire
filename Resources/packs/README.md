# 纹理包目录说明

所有纹理包统一存放在 `Resources/packs/<pack_id>/` 下，游戏启动及打开「游戏设置」时会自动扫描此目录：

```text
Resources/packs/
  default/                               # 默认纹理包（兜底来源）
    pack.txt                             # name=... / description=...
    images/cards/<id>.png                # 卡牌插画（支持 .png / .jpg / .jpeg）
    images/pieces/base_ally.png          # 己方棋子底座（白色圆盘底座）
    images/pieces/base_enemy.png         # 敌方棋子底座（红色圆盘底座）
    images/characters/<character_id>.png # 角色 2D 立牌（如 lantern_keeper.png）
    images/characters/default.png        # 角色 2D 立牌缺失时的默认回退图
    images/enemies/<template_id>.png     # 敌人 2D 立牌（如 ash_wolf.png / corrupt_vine.png / ember_knight.png）
    images/enemies/default.png           # 敌人 2D 立牌缺失时的默认回退图
    audio/cards/<id>.mp3                 # 卡牌音效（支持 .mp3 / .wav / .ogg）
    audio/cards/default_*.mp3            # 同类型卡牌回退音效
  <custom_pack>/                         # 自定义纹理包（只需放置要替换的文件）
    pack.txt
    images/cards/strike.png
    images/pieces/base_ally.png
    images/characters/lantern_keeper.png
    images/enemies/ash_wolf.png
    audio/cards/strike.ogg
```

## 解析与回退规则

1. 优先在当前选中纹理包内查找相对路径（例如 `images/cards/strike.png`、`images/pieces/base_ally.png`、`images/enemies/ash_wolf.png`），并按 `.png` → `.jpg` → `.jpeg` 尝试扩展名回退。
2. 若当前纹理包未提供该文件，自动回退到 `default` 纹理包。
3. 角色与敌人立牌在指定资源键缺失时，进一步回退到 `images/characters/default.png` 或 `images/enemies/default.png`；若仍缺失，战斗棋盘将自动使用程序化绘制的纸片立牌/底座占位表现，保证不崩溃。
4. Windows 端使用系统自带 `winmm` MCI 音频后端，原生支持 `.mp3` 与 `.wav`（不依赖 `MSVCR110.dll`）；单卡音效缺失时进一步按卡牌类型回退到 `default_attack` / `default_skill` / `default_power`。
