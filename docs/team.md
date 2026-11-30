# 团队信息与约定

> 第一次组会填完本表；这也是 Git 演练的第一个 PR。

## 成员

| 成员 | 姓名 | 学号 | 角色 | 主责模块 | Git 用户名 | 备份 |
|---|---|---|---|---|---|---|
| A |  |  | 组长 / 战斗核心 & 集成 | `Classes/core/`、CMake、发布 |  | D |
| B |  |  | 内容 & 敌人 AI | `Classes/data/`、`Resources/config/` |  | A |
| C |  |  | 表现 & 交互 | `Classes/scenes/` |  | D |
| D |  |  | 联机 & 工程 | `Classes/net/`、`scripts/`、存档 |  | A |

## 仓库与分支

- 远程仓库：`____________________________`
- 主分支：`main`（保护，PR 合并）
- 分支命名：`feat/`、`fix/`、`docs/`
- 合并窗口：周二、周五 21:00
- 代码风格：Google C++ Style；提交信息用 Conventional Commits

## 沟通

- 群：`____________________________`
- 每天 15 分钟异步站会：昨天完成 / 今天计划 / 阻塞
- 卡住超过 2 小时：直接在群里求助，不憋着

## 约定

- 不提交 `build/`、引擎、exe、token。
- 公共头文件（`BattleState.h`、`CMakeLists.txt`、`cards.json` schema）改动前先沟通。
- 每个 PR 至少一位非作者 review；UI 改动附截图。
- AI 生成代码必须标注并理解，答辩可能被问。
