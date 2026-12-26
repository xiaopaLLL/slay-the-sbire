# 杀避尖塔（Slay-the-sBire）

《程序设计范式》课程项目。基于 **C++17** 与 **Cocos2d-x 3.17** 实现的 Roguelike 卡牌构筑游戏，支持 **单机爬塔**、**双人局域网合作（LAN Co-op）** 与 **无图形控制台模式**。

项目重点实践面向对象建模、分层解耦架构与多入口复用：核心规则层不依赖任何图形引擎或网络库，由 CMake 静态边界检查强制守护；单机、双人联机与控制台共用同一套整章规则引擎，客户端统一通过 `IGamePort` 只读视图驱动界面与动画。

| 主菜单界面 | 战斗界面 |
| :---: | :---: |
| ![主菜单预览](docs/images/preview-menu.png) | ![战斗预览](docs/images/preview-battle.png) |

---

## 一、快速安装与运行

### 1. 环境要求

- **操作系统**：Windows 10 / 11
- **编译器**：Visual Studio 2022 或 Visual Studio 2026（需勾选「使用 C++ 的桌面开发」与 Windows SDK）
- **构建工具**：CMake 3.20 及以上
- **游戏引擎**：Cocos2d-x 3.17.0 或 3.17.2 完整包（目录中需包含 `cocos/`、`external/`、`cmake/`，建议放在无中文、无空格路径下，如 `D:/cocos2d-x-3.17`）

可使用自检脚本检查本机环境：

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\setup.ps1
```

### 2. 配置与构建

在仓库根目录打开 PowerShell，将 `COCOS2D_X_ROOT` 替换为本机 Cocos2d-x 路径后执行配置与构建：

```powershell
# 示例：Visual Studio 2022（VS 2026 请将生成器改为 "Visual Studio 18 2026"）
$cocos = "D:/cocos2d-x-3.17"
cmake -S . -B build -G "Visual Studio 17 2022" -A Win32 "-DCOCOS2D_X_ROOT=$cocos"
cmake --build build --config Release --parallel
```

> 若使用 VS 2026 且已设置环境变量 `COCOS2D_X_ROOT`，也可直接运行 `.\scripts\build.ps1`。

### 3. 启动游戏

- **图形界面（推荐）**：

  ```powershell
  .\scripts\run.ps1
  # 或直接运行可执行文件（需保持同级目录中的 DLL、fonts/ 与 packs/ 完整）
  .\build\bin\slay-the-sbire\Release\slay-the-sbire.exe
  ```

- **单机游玩**：主菜单点击「单人模式」选择角色，进入地图后先点击起点，再沿高亮分支逐层推进至首领战。战斗中点击手牌后再点敌方目标（或「打出选中」）出牌。
- **双人局域网联机**：主菜单点击「双人联机」。房主选择「创建房间」（默认端口 `32172`），队友选择「加入房间」并填写房主 IPv4 地址（同机双开可填 `127.0.0.1`）与端口；双方选角准备后由房主开局。
- **无图形控制台模式**（用于快速演示与随机种子回归）：

  ```powershell
  .\build\Release\sbire_console.exe                              # 手动交互
  .\build\Release\sbire_console.exe --auto --seed 42             # 自动演示（默认角色）
  .\build\Release\sbire_console.exe --auto --seed 42 --character dancer
  ```

### 4. 运行自动化测试

构建完成后可直接运行全部无窗口单元测试与双进程联机回归：

```powershell
.\build\Release\core_tests.exe                 # 单场战斗规则测试
.\build\Release\run_tests.exe                  # 整章流程、地图、房间与本地端口测试
.\build\Release\coop_tests.exe                 # 联机协议、双人战斗、断线与整章通关测试
.\scripts\test-coop.ps1 -BuildDir build        # 启动独立房主/客机双进程验证真实 TCP 联机通关
```

---

## 二、已实现功能

### 1. 角色与核心机制

| 角色 | 初始生命 | 初始遗物 | 专属被动机制 | 初始牌组 |
| --- | ---: | --- | --- | --- |
| **捧腹奶蛙** | 70 | 护肚贴（开战 +5 护盾） | **厚肚皮**：从第 2 回合起，回合开始保留上轮剩余护盾的一半（向下取整） | 10 张，独立防御/爆发奖励池 |
| **不知火蛙** | 62 | 安迪写真（开战 +1 力量） | **嘎嘎提拉赛**：每回合每打出第 3 张牌，对所有存活敌人额外造成 3 点伤害 | 10 张，独立低费/连击/毒素奖励池 |

### 2. 卡牌、遗物、敌人与地图

- **25 种卡牌**：覆盖攻击与技能两类，支持单体/群体/自身目标，通过可组合的 `Effect` 对象实现伤害、护盾、中毒、毒爆（消耗中毒层数结算爆发伤害）、治疗、抽牌及多段攻击。
- **5 件遗物**：`护肚贴`、`安迪写真`、`过期豆奶`（打技能牌附加中毒）、`发声盒`（回合结束抽牌）、`特浓奶瓶`（最大生命 +8），基于统一事件钩子（开战、出牌、回合结束）触发。
- **10 种敌人与动态意图 AI**：包含 5 种普通敌（`奶狗`、`豆奶`、`奶鼠`、`奶豆`、`奶蛋`）、3 种精英敌（`奶鸡`、`奶猫`、`奶屎`）与 2 名首领（`彩虹奶蛙`、`吼啦奶蛙`）。敌人意图会在玩家每次出牌后根据当前护盾、中毒与剩余血量实时重算。
- **16 层随机分支地图**：采用 7 列 × 15 层随机游走生成算法（第 0 层起点、第 1 层战斗、第 9 层宝箱、第 15 层休息处、第 16 层首领），保证边不交叉、全图连通且存在路线汇合，并内置结构自检 `RunMap::validate()`。

### 3. 双人局域网合作（协议 v4）

- **房主权威同步**：基于原生 WinSock2 非阻塞 TCP 传输，采用「4 字节大端长度 + RapidJSON」封包，支持协议/规则/内容三元版本号校验与心跳超时席位回收。
- **协同战斗与推进**：双方独立构筑牌组与手牌，回合内可自由交错出牌，悬停手牌时实时向队友展示预览卡片；支持选路投票（分票随机抽选）、休息处互相照料、公共宝箱撞选猜拳分配、非首领战阵亡队友 1 血获救与增量战斗日志同步。

### 4. 图形界面与本地服务

- **逻辑与表现解耦**：出牌确认后规则层即时完成结算并生成有序 `BattleStep`，前端 `BattlePage` 与 `QueueView` 按序列播放飞牌、攻击位移、受击反馈与音效，支持快进动画倍率。
- **可切换资源包系统**：`ResourcePackManager` 自动扫描 `Resources/packs/` 目录，支持「当前包 → 默认包 → 兜底路径」及多扩展名回退解析；内置 `default`（经典奶蛙）与 `museum`（奶蛙名画）两套资源包，可在设置界面实时预览并热切换。
- **异步音频与设置持久化**：Windows 端通过独立后台线程封装 MCI（`WinMciWorker`）播放 MP3/WAV 音效，避免音频解码阻塞主渲染线程；`GameSettings` 负责主音量、音效音量、静音、快进动画、FPS 开关与当前资源包的本地持久化。

---

## 三、系统架构

### 1. 分层架构图

项目通过 [check-boundaries.cmake](scripts/check-boundaries.cmake) 在每次编译前静态检查 `#include` 依赖边界，确保下层规则代码绝对不反向依赖上层图形或网络模块。

```mermaid
flowchart TB
    subgraph L4["表现与客户端服务层（依赖 Cocos2d-x / WinMM）"]
        APP["AppDelegate"]
        SCENES["scenes/ 场景层<br/>MainMenuScene · SoloSelectScene · CoopScene · GameScene · MapPage · RoomPages"]
        UI["ui/ 控件层<br/>BattlePage · BattleBoardView · HandView · QueueView · CardWidget · UnitWidget · SettingsDialog · DeckDialog"]
        SVC["services/ 服务层<br/>ResourcePackManager · AudioService · GameSettings"]
    end

    subgraph L3["统一视图端口与联机层（无 Cocos 依赖）"]
        PORT["play/ 统一接口<br/>IGamePort · LocalGamePort · GameView · BattleStep"]
        NET["net/ 局域网传输<br/>CoopPeer · CoopProtocol(v4) · LanTransport(TCP)"]
        COOP["coop/ 联机协调<br/>CoopSession · CoopActions"]
    end

    subgraph L2["整局流程层（纯 C++17）"]
        RUN["run/ 关卡会话<br/>GameSession · RunState · RunMap · RoomRules · Encounter · BattleBuilder"]
        CLI["console/ 控制台入口<br/>main_console · ActRunner"]
    end

    subgraph L1["核心规则与内容库（纯 C++17）"]
        CORE["core/ 战斗规则引擎<br/>BattleEngine · BattleState · Actor · Card · Effect · Deck · Enemy · Relic · Rng"]
        DATA["data/ 静态内容库<br/>CardLibrary · CharacterLibrary · EnemyLibrary · RelicLibrary"]
    end

    APP --> SCENES
    SCENES --> UI
    SCENES --> PORT
    SCENES --> NET
    UI --> SVC
    UI --> PORT
    UI --> DATA
    SVC --> DATA
    NET --> PORT
    NET --> COOP
    PORT --> RUN
    COOP --> RUN
    CLI --> RUN
    RUN --> CORE
    RUN --> DATA
    DATA --> CORE
```

### 2. 模块边界约束

| 模块目录 | 职责 | 依赖约束（由 `check_boundaries` 强制检查） |
| --- | --- | --- |
| `Classes/core` | 单场战斗状态机、卡牌效果、伤害/护盾/中毒结算、敌人与遗物基类 | 零外部依赖，禁止引用 `data/`、`run/`、`play/`、`coop/`、`net/`、`cocos2d` |
| `Classes/data` | 25 张卡牌、2 名角色、10 种敌人、5 件遗物的工厂与只读元数据 | 仅依赖 `core/` |
| `Classes/run` | 16 层地图生成、跨战状态继承、房间流转与单/双人统一会话 `GameSession` | 仅依赖 `core/` 与 `data/` |
| `Classes/play` | 面向前端的只读视图 `GameView`、增量演出帧 `BattleStep` 与 `IGamePort` | 不依赖图形与网络库 |
| `Classes/coop`、`Classes/net` | 双人大厅状态、权威裁决 `CoopSession`、JSON 编解码与 TCP 传输 | 不依赖 `cocos2d`，`net/` 不直接持有战斗实体 |
| `Classes/scenes`、`Classes/ui`、`Classes/services` | Cocos2d-x 场景、战斗棋盘/手牌控件、资源包与异步音频服务 | 禁止直接操作 `BattleEngine`/`GameSession`/`Card` 实体，只通过 `IGamePort` 与 `CardInfo` 通信 |

---

## 四、核心流程图

### 1. 整局状态与场景流转

```mermaid
flowchart LR
    MENU["主菜单<br/>MainMenuScene"] -->|单人模式| SOLO["选角页<br/>SoloSelectScene"]
    MENU -->|双人联机| COOP["联机大厅<br/>CoopScene"]
    MENU -->|设置| SET["设置弹窗<br/>SettingsDialog"]

    SOLO -->|LocalGamePort| MAP
    COOP -->|CoopPeer 移交连接| MAP

    subgraph GAME["整章主场景 GameScene"]
        MAP["分支地图<br/>MapPage"] --> BATTLE["普通 / 精英战<br/>BattlePage"]
        MAP --> REST["休息处<br/>回血 / 照料队友"]
        MAP --> CHEST["宝箱<br/>领取 / 猜拳分遗物"]
        MAP --> BOSS["第 16 层首领战<br/>BattlePage"]

        BATTLE -->|胜利| REWARD["战后选牌<br/>三选一或跳过"]
        REWARD -->|精英额外掉落| RELIC["遗物奖励"]
        REWARD -->|普通战完成| MAP
        RELIC --> MAP
        REST --> MAP
        CHEST --> MAP

        BOSS -->|胜利| WIN["通关结算"]
        BATTLE -->|全员阵亡| LOSE["败北结算"]
        BOSS -->|全员阵亡| LOSE
    end

    WIN --> MENU
    LOSE --> MENU
```

### 2. 单场战斗出牌结算与动画播放流程

```mermaid
flowchart TD
    START(["玩家点击手牌并选定目标"]) --> SUBMIT["BattlePage 通过 IGamePort::submit 提交 PlayCard"]
    SUBMIT --> VALID{"BattleEngine 校验<br/>回合 / 能量 / 令牌 / 目标"}
    VALID -->|不合法| REJECT["拒绝操作，保留手牌与能量并提示原因"]
    VALID -->|合法| SETTLE["扣除能量 -> 依次执行 Effect -> 触发 Relic -> 检查角色被动"]
    SETTLE --> INTENT["刷新所有存活敌人的动态意图"]
    INTENT --> ENDCHK{"战斗是否分出胜负?"}
    ENDCHK -->|未结束| STEP["生成 BattleStep 增量帧与战斗日志"]
    ENDCHK -->|胜利 / 败北| WRITEBACK["GameSession 写回生命/胜场并切至奖励或终局"]
    WRITEBACK --> STEP
    STEP --> PLAY["QueueView 飞牌入场 -> 抵达后触发立牌动作、血条更新与卡牌音效"]
    PLAY --> TURNCHK{"所有存活玩家是否结束回合?"}
    TURNCHK -->|否| START
    TURNCHK -->|是| ENEMY["结算玩家与敌方中毒 -> 存活敌人依次执行意图 -> 进入下一回合"]
    ENEMY --> PLAY
```

### 3. 双人局域网联机同步时序

```mermaid
sequenceDiagram
    participant H as 房主前端 (GameScene)
    participant HP as 房主 CoopPeer + CoopSession
    participant GP as 客机 CoopPeer
    participant G as 客机前端 (GameScene)

    G->>GP: 发起连接 (IP + Port)
    GP->>HP: TCP Join (protocol=4, rules=1, content=1)
    HP-->>GP: Snapshot (大厅视图)

    Note over H,G: 双方选角并准备后房主开局，进入共享地图与战斗

    G->>GP: 悬停手牌 Preview(token)
    GP->>HP: Message::Preview
    HP-->>H: 展示队友悬停预览卡（不推进 revision）

    G->>GP: 提交出牌 PlayCard
    GP->>HP: Message::Action (Command)
    HP->>HP: CoopSession 校验并推进 GameSession
    HP-->>H: 本地交付 BattleStep 与新视图
    HP-->>GP: Message::Snapshot (新视图 + 增量日志 + events)
    GP-->>G: 校验回执、恢复本地日志并交付 BattleStep

    Note over H,G: 两端各自按序播放飞牌动画与本地资源包音效
```

---

## 五、目录结构与构建目标

### 1. 目录结构

```text
slay-the-sbire/
├── Classes/
│   ├── core/          # 纯 C++ 单场战斗规则引擎
│   ├── data/          # 卡牌、角色、敌人、遗物内容库
│   ├── run/           # 地图生成、遭遇池、房间规则与整局会话
│   ├── play/          # IGamePort 统一端口、只读视图与演出步进
│   ├── coop/          # 双人合作权威协调层
│   ├── net/           # TCP 传输、JSON 协议编解码与对等端封装
│   ├── scenes/        # 主菜单、选角、联机大厅、整章与地图场景
│   ├── ui/            # 战斗棋盘、手牌、飞牌队列、弹窗与主题控件
│   ├── services/      # 资源包管理、异步音频服务与本地设置持久化
│   ├── console/       # 无图形命令行入口
│   └── AppDelegate.*  # Cocos2d-x 应用生命周期入口
├── Resources/
│   ├── fonts/         # 内置中文字体（ZCOOLKuaiLe-Regular.ttf）
│   └── packs/         # 可切换资源包（default / museum）
├── tests/             # core_tests / run_tests / coop_tests 源码
├── scripts/           # 环境自检、构建、运行、联机回归与边界检查脚本
├── proj.win32/        # Windows 入口与程序图标资源
├── docs/              # 设计文档、联机说明与界面预览图
└── CMakeLists.txt     # 全部可执行目标与依赖检查定义
```

### 2. CMake 构建目标一览

| 目标名称 | 依赖 Cocos2d-x | 说明 |
| --- | :---: | --- |
| `slay-the-sbire` | 是 | 完整图形界面客户端（自动复制 DLL、字体与资源包至输出目录） |
| `sbire_console` | 否 | 无图形命令行版本，支持手动交互与 `--auto --seed` 自动演示 |
| `core_tests` | 否 | 单场战斗核心规则单元测试 |
| `run_tests` | 否 | 内容库、地图生成、遭遇难度带、整局会话与 `LocalGamePort` 测试 |
| `coop_tests` | 否 | 联机协议编解码、增量日志、双人规则、网络断线及全角色组合通关测试 |
| `check_boundaries` | 否 | 编译期静态依赖边界检查目标（其余目标构建前自动执行） |
