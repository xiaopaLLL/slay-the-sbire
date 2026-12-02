# 烬途 EmberPath

> 2026 年《程序设计范式》期末项目 · 选题三「联机卡组构筑冒险」
> 四人小组 · Cocos2d-x 3.17.2 + C++17 + 局域网双人合作

## 1. 项目一句话

一款单机可完整通关、支持局域网双人合作的卡牌构筑冒险游戏：选择角色，沿分支地图挑战敌人，在回合制战斗中使用卡牌与遗物，战后调整牌组，最终击败章节首领。

> 游戏名、角色与题材均为**建议方案**，可在第一次组会后替换；不影响本文档中的工程结构、分工与 Git 规范。

## 2. 选题三基础功能对照

| 文档要求 | 本项目实现位置（规划） |
|---|---|
| 至少 2 个可玩角色，独立初始牌组与专属机制 | `Resources/config/characters.json`、`Classes/core/` |
| 抽牌堆 / 手牌 / 弃牌堆 / 能量 / 结束回合 / 洗牌 | `BattleEngine`、`Deck`、`BattleScene` |
| 伤害、护盾、中毒及结算顺序 | `Effect` 体系、`BattleEngine::resolve*` |
| 至少 3 种遗物，覆盖战斗开始 / 出牌 / 回合结束 | `Relic` + `EventBus` |
| 2 种普通敌人 + 1 个首领，敌人意图可见 | `Enemy`、`Intent`、`enemies.json` |
| 1 章原创冒险、分支路线、战后选牌、首领战 | `MapScene`、`MapGenerator`、`RewardScene` |
| 局域网双人合作：创建/加入房间、准备、战斗 | `Classes/net/`、`LobbyScene` |

## 3. 技术栈

- **引擎**：Cocos2d-x 3.17.2（Win32，官方预编译第三方库）
- **语言**：C++17
- **构建**：CMake 3.20+ / Visual Studio 2026（MSVC v145）
- **UI**：`cocos2d::ui` + 代码布局（1280×720 设计分辨率）
- **数据**：JSON（卡牌、敌人、遗物、地图配置）
- **联机**：Winsock2 TCP + 长度前缀 JSON 消息；房主权威（host-authoritative）状态同步
- **测试**：独立控制台测试目标，核心规则不依赖 Cocos2d-x
- **版本控制**：Git + GitHub/Gitee 私有仓库 + PR

## 4. 目录结构

```
final_project/
├─ Classes/
│  ├─ AppDelegate.*           # 引擎入口
│  ├─ core/                   # 纯 C++ 战斗规则（不依赖 cocos2d）
│  ├─ scenes/                 # 菜单、地图、战斗、结算、联机大厅
│  ├─ net/                    # TCP、协议、房间会话
│  └─ data/                   # JSON 加载与校验
├─ Resources/
│  ├─ config/                 # cards / enemies / relics / maps
│  ├─ fonts/
│  └─ images/
├─ tests/                     # 规则单元测试（独立可执行文件）
├─ docs/                      # 环境、Git、分工、设计、答辩
├─ scripts/                   # setup / build / run
├─ third_party/               # 第三方源码（与自研代码分目录）
├─ CMakeLists.txt
└─ README.md
```

## 5. 快速开始

```powershell
# 1. 检查环境（VS2026 C++ 工作负载、CMake、Git、Python）
powershell -ExecutionPolicy Bypass -File .\scripts\setup.ps1

# 2. 一键构建（默认 Release / Win32）
.\scripts\build.ps1

# 3. 运行
.\scripts\run.ps1

# 4. 核心规则测试
.\build\Release\core_tests.exe
```

手动构建：

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A Win32 `
  -DCOCOS2D_X_ROOT="D:/dev/cocos2d-x-3.17.2-full/cocos2d-x-3.17.2"
cmake --build build --config Release --parallel
```

产物：

```
build\bin\EmberPath\Release\EmberPath.exe   # 游戏
build\Release\core_tests.exe                # 规则测试
```

详细步骤与常见错误见 [docs/01-环境搭建.md](docs/01-环境搭建.md)。

### 当前状态（2026-11-30）

- [x] VS2026 + CMake 4.4 + Cocos2d-x 3.17.2 完整包构建通过
- [x] 主菜单 / 战斗骨架可运行（Win32 Release）
- [x] `core_tests.exe` 6 项测试通过（伤害/护盾、中毒、出牌、非法目标、能量不足、回合）
- [ ] 地图、奖励、遗物、敌人意图、联机（后续迭代）

## 6. 协作入口

- 项目说明解读与选题确认：[docs/00-项目说明解读.md](docs/00-项目说明解读.md)
- 不用 `cocos` 命令创建工程：[docs/09-不用cocos命令创建工程.md](docs/09-不用cocos命令创建工程.md)
- 虚拟机隔离开发环境：[docs/10-虚拟机开发环境.md](docs/10-虚拟机开发环境.md)
- VS2015 + Python 2.7 专用虚拟机：[docs/11-VS2015-Python2虚拟机.md](docs/11-VS2015-Python2虚拟机.md)
- 第一次使用 Git：先读 [docs/02-Git协作教程.md](docs/02-Git协作教程.md)
- 分工与里程碑：[docs/03-分工与里程碑.md](docs/03-分工与里程碑.md)
- 系统设计与答辩要点：[docs/04-系统设计.md](docs/04-系统设计.md)、[docs/05-答辩准备.md](docs/05-答辩准备.md)
- 当前实现与答辩口径：[docs/12-当前实现与答辩口径.md](docs/12-当前实现与答辩口径.md)
- 运行时调用链（main → pipeline）：[docs/13-运行时调用链.md](docs/13-运行时调用链.md)
- 完整运行流程图（含类图/时序图）：[docs/14-完整运行流程图.md](docs/14-完整运行流程图.md)
- 规则草案：[docs/规则说明.md](docs/规则说明.md)
- 第一次组会议程：[docs/08-第一次组会.md](docs/08-第一次组会.md)
- 提交材料清单：[docs/07-提交材料清单.md](docs/07-提交材料清单.md)

## 7. 提交物清单

- [ ] 源码（含 `Classes/`、`Resources/`、`CMakeLists.txt`）
- [ ] 可执行程序 + 运行所需 DLL/资源
- [ ] 项目文档（设计、规则、构建、操作说明）
- [ ] Git 仓库地址（保留每人提交记录）
- [ ] AI 使用记录（如有 AI 生成代码）
- [ ] 第三方库/素材来源与许可证说明

## 8. 声明

- 本项目为课程原创作业；参考的开源项目、第三方库与素材均在 `docs/06-第三方与AI声明.md` 中注明来源、用途与许可证。
- 使用 AI 生成的代码必须由负责成员完全理解，并在文档中标注文件/模块；答辩时可能被提问。
