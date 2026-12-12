# 纹理包目录说明

所有纹理包统一存放在 `Resources/packs/<pack_id>/` 下，游戏启动及打开「游戏设置」时会自动扫描此目录：

```text
Resources/packs/
  default/                     # 默认纹理包（兜底来源）
    pack.txt                   # name=... / description=...
    images/cards/<id>.png      # 卡牌插画（支持 .png / .jpg）
    audio/cards/<id>.mp3       # 卡牌音效（支持 .mp3 / .ogg）
    audio/cards/default_*.mp3  # 同类型卡牌回退音效
  <custom_pack>/               # 自定义纹理包（只需放置要替换的文件）
    pack.txt
    images/cards/strike.png
    audio/cards/strike.ogg
```

## 解析与回退规则

1. 优先在当前选中纹理包内查找相对路径（例如 `Card::imagePath()` 返回的 `images/cards/strike.png`）。
2. 若当前纹理包未提供该文件，自动回退到 `default` 纹理包。
3. Windows 端使用系统自带 `winmm` MCI 音频后端，原生支持 `.mp3` 与 `.wav`（不依赖 `MSVCR110.dll`）；单卡音效缺失时进一步按卡牌类型回退到 `default_attack` / `default_skill` / `default_power`。
