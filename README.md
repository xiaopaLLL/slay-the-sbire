# slay-the-sbire

《程序设计范式》四人课程项目。支持单机与双人局域网合作，使用 C++17 和 Cocos2d-x 3.17.2。玩家在「灰烬回廊」选路，通过战斗调整牌组，在宝箱和精英战中收集遗物，击败本章首领。

**[单机与联机重构总览](docs/单机与联机重构总览.md)** · [从 core 开始读代码](docx/代码手册/core/README.md) · [完整代码手册](docx/代码手册/README.md) · [近期变更与验证结果](docx/代码手册/源码复核.md) · [项目文档目录](docs/README.md)

[![灰烬舞者对战灰蛾，早期界面中的出牌队列和战斗日志](docs/images/gameplay/dancer-turn-1.png)](docs/16-图形界面操作说明.md)

## 当前怎么玩

**双人**在主菜单点「双人合作 · 局域网」。一人建房，另一人输入房主的 IPv4 和端口（默认 `32172`）。两人选角、准备，由房主开始。可以选同一角色。[建房、打牌与通关步骤](docs/联机/08-运行与验收.md)

**单机**从主菜单直接选择角色。先点起点，再选高亮的下一站。滚轮可上下浏览分支路线。地图包含 15 行房间，前后另有起点和首领，第 9 行为宝箱，第 15 行为营火。

| 角色 | 初始生命 | 开战遗物 | 每回合的特点 |
| --- | ---: | --- | --- |
| 守灯人 | 70 | 余烬灯，开战获得 5 盾 | 从第 2 回合起保留上轮剩余护盾的一半，向下取整 |
| 灰烬舞者 | 62 | 余烬铃，开战获得 1 力量 | 本回合每结算 3 张牌，对所有活敌额外造成 3 点伤害 |

两人各带 10 张牌。每个玩家回合能量恢复到 3，尝试抽 5 张。地图和战斗页都能点「牌组」查看自己的整副牌。先点手牌，再点敌方棋子或「打出选中」。右侧可切换战况与日志。单机和联机都在确认出牌时完成结算，画面按顺序播放，日志保留本场完整记录。普通战有单敌和双敌，精英和首领各出一名。普通或精英战胜利后可选一张牌或跳过，精英遗物单独处理。击败余烬骑士或噬灯者即通关。

[图形操作与战斗复盘](docs/16-图形界面操作说明.md) · [规则说明](docs/规则说明.md) · [25 种卡牌](docx/代码手册/data/卡牌card模块.md#具体卡牌) · [10 种敌人](docx/代码手册/data/enemy.md#十种敌人的行动规则) · [5 件遗物](docx/代码手册/data/遗物模块relic.md)

## 构建与启动

当前实现位于 [`feat/console-act` 分支](https://github.com/xiaopaLLL/slay-the-sbire/tree/feat/console-act)。首次获取时指定分支，已有仓库直接进入含 `CMakeLists.txt` 的根目录。

```powershell
git clone --branch feat/console-act https://github.com/xiaopaLLL/slay-the-sbire.git
Set-Location slay-the-sbire
```

准备 Windows C++ 桌面开发工具、Windows SDK、CMake 和 Cocos2d-x 3.17.2 完整包。以下 PowerShell 示例使用 VS 2022、Win32、Release。把引擎路径换成本机包含 `cocos/`、`cmake/` 和 `external/` 的目录。VS 2026、CMD 命令和常见报错见[环境搭建](docs/01-环境搭建.md)。

```powershell
$cocos = 'D:/cocos_3172/cocos2d-x-3.17.2'
cmake -S . -B build/local -G "Visual Studio 17 2022" -A Win32 "-DCOCOS2D_X_ROOT=$cocos"
cmake --build build/local --config Release --parallel 2 -- /p:CL_MPCount=2
```

成功后，在仓库根目录按需运行以下程序。

```powershell
# 单场战斗与整局测试
.\build\local\Release\core_tests.exe
.\build\local\Release\run_tests.exe
.\build\local\Release\coop_tests.exe

# 本机开两个独立进程，测试局域网协议和整章通关
.\scripts\test-coop.ps1 -BuildDir build/local

# 无窗口运行，第一条手动，后两条自动
.\build\local\Release\sbire_console.exe
.\build\local\Release\sbire_console.exe --auto --seed 42
.\build\local\Release\sbire_console.exe --auto --seed 12345 --character dancer

# 图形版，保留同目录的 DLL 和 Resources
.\build\local\bin\slay-the-sbire\Release\slay-the-sbire.exe
```

控制台输入列表序号选路或出牌，输入 `0` 结束回合或跳过选牌。单敌目标由程序选择生命最低的活敌。自动演示有胜有负，退出码 1 也可能代表正常战败。[构建目标、测试覆盖与脚本差异](docx/代码手册/构建与测试.md) · [控制台操作](docs/15-单层通关原理流程图.md) · [两局通关复盘](docx/代码手册/run/完整对局复盘.md)

## 到哪里改代码

| 任务 | 源码 | 阅读入口 |
| --- | --- | --- |
| 查出牌、状态、回合顺序 | [core](Classes/core) | [单场战斗](docx/代码手册/core/README.md) |
| 调角色、牌池、遗物和敌人 | [data](Classes/data) | [卡牌定义](Classes/data/CardLibrary.cpp) · [角色与牌池](Classes/data/CharacterLibrary.cpp) |
| 改整局流程与个人进度 | [run](Classes/run) | [共用会话](Classes/run/GameSession.cpp) · [房间规则](Classes/run/RoomRules.cpp) |
| 追踪点击、回执和画面更新 | [play](Classes/play) | [统一入口](Classes/play/IGamePort.h) · [按席生成视图](Classes/play/GameView.cpp) |
| 改大厅、协议与连接 | [coop](Classes/coop) · [net](Classes/net) | [联机协调](Classes/coop/CoopSession.cpp) · [共用架构](docs/联机/10-单机与联机共用架构.md) |
| 改页面、切换与控制台输入 | [scenes](Classes/scenes) · [console](Classes/console) | [游戏场景](Classes/scenes/GameScene.cpp) · [战斗页](Classes/ui/BattlePage.cpp) · [控制台](Classes/run/ActRunner.cpp) |
| 查手牌、棋盘、日志和动画 | [ui](Classes/ui) | [控件关系](docx/代码手册/ui/README.md) |
| 换素材、调声音和设置 | [services](Classes/services) · [资源包](Resources/packs/README.md) | [设置、资源与音频](docx/代码手册/services/README.md) |
| 验证修改 | [tests](tests) · [scripts](scripts) · [CMake](CMakeLists.txt) | [改动检查](docx/代码手册/改动检查.md) |

## 双人联机设计

**本版联机协议为 v4。** 房主与客机均需重新构建或使用同一版本的程序。

[双人局域网合作](docs/联机/README.md)支持从建房到首领战的完整一章。两人可以自由交错出牌，悬停只会展示当前一张。双方独立构筑，共同投票选路、分配遗物、在营火互相照料。开局后中断无法续玩。[13 项规则](docs/联机/README.md#规则决策表) · [运行与双机验收](docs/联机/08-运行与验收.md) · [代码与消息](docs/联机/09-代码与消息.md)

## 课程范围与资料

当前只支持两名玩家手动连接，没有互联网匹配、冒险存档或排行榜。设置可以保存，卡牌与敌人从 C++ 内容库加载。[2026-12-09 的归档](archive/README.md)保留了守灯人与焚香师的历史版本，不参与当前构建。

团队的[第三方与 AI 声明](docs/06-第三方与AI声明.md)区分了实际依赖与早期选型。[AI 使用记录](docs/ai-logs/)按日期存放。提交前还需由素材提供者核对资源来源与许可，成员核对各自负责的代码与记录。

[当前实现与答辩](docs/12-当前实现与答辩口径.md) · [分工计划](docs/03-分工与里程碑.md) · [Git 规范](docs/git/git规范.md) · [提交清单](docs/07-提交材料清单.md)
