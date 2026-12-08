# 共享仓库 Git 基础教程（四人小组版）

> 目标：四个人在**同一个远程仓库**里协作，任何人随时能拉取别人的代码，任何一次合并都能追溯到具体的人。
> 读者假设：只用过 `git clone`，或者完全没用过 Git。所有命令都在 **PowerShell** 下执行。

---

## 0. 先理解 5 个概念

| 概念 | 一句话解释 | 在本项目中的对应 |
|---|---|---|
| 仓库 repository | 一个被 Git 管理的文件夹 | 我们的 `slay-the-sbire` |
| 提交 commit | 一次有说明的代码快照 | “完成抽牌堆洗牌逻辑” |
| 分支 branch | 从某条提交长出来的独立开发线 | `feat/battle-core` |
| 远程 remote | 托管在 GitHub/Gitee 上的仓库 | `origin` |
| 合并 merge | 把一条分支的改动并回另一条 | PR 合并到 `main` |

四个人的代码**不是**靠微信传压缩包，而是：

```
队友 A 的电脑  ──push──▶  远程仓库 origin  ──pull──▶  队友 B/C/D 的电脑
```

---

## 1. 一次性配置（每人每台电脑做一次）

### 1.1 确认 Git 已安装

```powershell
git --version
# git version 2.55.0.windows.3   （版本不低于 2.30 即可）
```

没有就去 <https://git-scm.com/download/win> 安装，安装时保持默认选项即可。

### 1.2 设置真实姓名和邮箱（重要）

课程组会用提交记录核查个人贡献，**不要用昵称、不要四个人共用一个身份**。

```powershell
git config --global user.name "张三"
git config --global user.email "zhangsan@example.com"
git config --global init.defaultBranch main
```

检查：

```powershell
git config --global --list
```

> 邮箱建议与 GitHub/Gitee 账号一致，这样提交会自动归属到你的头像。
> 如果邮箱不想公开，GitHub 设置里有 `no-reply` 邮箱，用它也可以。

### 1.3 Windows 换行与中文文件名

```powershell
# 检出时自动使用 Windows 换行，提交时统一为 LF
git config --global core.autocrlf true

# 让 git status 正常显示中文文件名，而不是 \344\270\255
git config --global core.quotepath false

# 中文日志不乱码
git config --global i18n.commitEncoding utf-8
git config --global i18n.logOutputEncoding utf-8
```

### 1.4 认证：SSH 或 PAT（二选一）

**方案 A：SSH（推荐，一次配置长期使用）**

```powershell
# 生成密钥，一路回车即可（不想设密码就直接回车）
ssh-keygen -t ed25519 -C "zhangsan@example.com"

# 查看公钥并复制
Get-Content "$env:USERPROFILE\.ssh\id_ed25519.pub"
```

把输出的 `ssh-ed25519 ...` 整行粘贴到：

- GitHub：Settings → SSH and GPG keys → New SSH key
- Gitee：设置 → SSH 公钥

测试：

```powershell
ssh -T git@github.com
# Hi username! You've successfully authenticated...
```

**方案 B：HTTPS + Personal Access Token**

GitHub 已不支持密码推送。到 Settings → Developer settings → Personal access tokens 生成 token（勾选 `repo`），推送时用户名填 GitHub 用户名，密码填 token。

> 不要把 token 写进代码、README 或聊天记录。泄露后立即撤销。

---

## 2. 创建共享仓库并邀请队友

### 2.1 GitHub

1. 组长登录 GitHub → New repository。
2. 名称：`slay-the-sbire`（或你们自己的项目名）。
3. 可见性：**Private**。
4. **不要**勾选 “Add a README / .gitignore / license”，因为本地已经有文件，勾选会造成首次推送冲突。
5. Create repository。
6. Settings → Collaborators → Add people，输入三位队友的 GitHub 用户名，邀请他们接受。

### 2.2 Gitee（国内网络更稳）

流程类似：新建仓库 → 私有 → 不初始化 → 管理 → 仓库成员管理 → 添加开发者。
Gitee 的 HTTPS 推送同样建议用私人令牌，不要用登录密码。

### 2.3 保护 `main` 分支

远程仓库 → Settings → Branches → Add branch protection rule：

- Branch name pattern：`main`
- 勾选：Require a pull request before merging
- 勾选：Do not allow force pushes
- 可选：Require approvals = 1

这样任何人不能直接往 `main` 强推，所有改动都留下 PR 记录，答辩时就是现成的分工证据。

---

## 3. 分支模型（四个人够用，不复杂）

只保留两类长期分支：

- `main`：随时可编译、可演示的稳定版本。**只通过 PR 合并**。
- `feat/*`、`fix/*`、`docs/*`：每人每个任务一条短分支，合并后删除。

命名示例：

```
feat/battle-core          战斗主循环
feat/cards-data           卡牌 JSON 与加载
feat/battle-ui            战斗界面
feat/lan-session          局域网房间与同步
fix/shuold-block-retain   修复护盾保留 bug
docs/defense-notes        答辩材料
```

规则：

1. 一条分支只做一件事，生命周期不超过 3 天。
2. 每天至少 `git pull --rebase` 一次 `main`，减少最后大冲突。
3. 合并前必须能本地编译通过（至少 `cmake --build` 成功）。
4. 合并后删除远程分支，保持仓库干净。

---

## 4. 每天的标准流程

### 4.1 开始新任务

```powershell
# 回到主分支并同步
git switch main
git pull --rebase

# 从最新 main 开新分支
git switch -c feat/battle-core
```

> 第一次 clone 后如果提示 `main` 不存在，用 `git switch -c main origin/main`。

### 4.2 开发与提交

先看自己改了什么：

```powershell
git status
git diff
```

只暂存需要的文件（不要 `git add .` 把 build 产物、引擎目录一起提交）：

```powershell
git add Classes/core/BattleEngine.h Classes/core/BattleEngine.cpp
git status
```

提交：

```powershell
git commit -m "feat(battle): add turn pipeline and energy reset"
```

一次提交只做一件事。不要出现 “改了一堆东西” 的提交。

### 4.3 推送并开 PR

```powershell
git push -u origin feat/battle-core
```

第一次推送后，终端会给出创建 PR 的链接；也可以到网页上：

- Base：`main`
- Compare：`feat/battle-core`
- 标题写清楚模块
- 描述里写：做了什么、怎么验证、影响哪些文件、截图（UI 改动）

### 4.4 合并后清理

PR 合并后：

```powershell
git switch main
git pull --rebase
git branch -d feat/battle-core
git push origin --delete feat/battle-core
```

---

## 5. 提交信息规范

采用简化版 Conventional Commits：

```
<type>(<scope>): <一句话说明>
```

| type | 用途 |
|---|---|
| `feat` | 新功能 |
| `fix` | 修 bug |
| `docs` | 文档 |
| `refactor` | 重构，不改行为 |
| `test` | 测试 |
| `build` | CMake/依赖/构建 |
| `chore` | 杂项 |

示例：

```
feat(battle): implement draw pile reshuffle
feat(net): add host-authoritative command relay
fix(relic): trigger burn relic at end of turn only
docs(git): add conflict resolution walkthrough
test(battle): cover block expiration and poison tick
```

不要写：

```
update
修改
111
最终版
真的最终版
```

---

## 6. 冲突处理（一定会遇到，不用慌）

冲突的本质：两个人改了**同一文件的同一区域**，Git 不知道该听谁的。

### 6.1 先保证工作区干净

```powershell
git status
# 如果有未提交改动，先 commit 或 git stash
```

### 6.2 拉取最新 main 并合并进自己的分支

```powershell
git switch main
git pull --rebase
git switch feat/battle-core
git merge main
```

如果冲突，Git 会提示：

```
CONFLICT (content): Merge conflict in Classes/core/BattleEngine.cpp
```

### 6.3 打开冲突文件

会看到：

```cpp
<<<<<<< HEAD
    energy_ = 3;
=======
    energy_ = maxEnergy_;
>>>>>>> main
```

处理原则：

1. **不要**无脑选一边，先读懂两边意图。
2. 手动改成最终想要的代码，删除 `<<<<<<<`、`=======`、`>>>>>>>` 三行标记。
3. 如果冲突太多，先找对方沟通，5 分钟沟通胜过 1 小时猜测。

### 6.4 标记已解决并提交

```powershell
git add Classes/core/BattleEngine.cpp
git commit -m "merge: resolve BattleEngine energy conflict with main"
git push
```

### 6.5 用 VS Code 可视化处理

VS Code 打开冲突文件，会显示 “Accept Current Change / Accept Incoming Change / Accept Both” 按钮。**仍然要读代码**，按钮只是帮你删标记。

### 6.6 预防冲突

- 每人负责的文件尽量不重叠；公共头文件改动先在群里说一声。
- 每天同步 `main`，不要憋一周再合并。
- 大改（重命名类、改接口）单独开分支，提前通知。

---

## 7. 撤销与回退（危险操作，先看懂）

### 7.1 还没 add，想丢弃某个文件的修改

```powershell
git restore Classes/core/BattleEngine.cpp
```

### 7.2 已经 add，想取消暂存

```powershell
git restore --staged Classes/core/BattleEngine.cpp
```

### 7.3 已经 commit，但还没 push，想改提交说明

```powershell
git commit --amend -m "feat(battle): correct commit message"
```

### 7.4 已经 push，想撤销某次提交

不要 `reset` 后强推。用 `revert` 生成一次反向提交：

```powershell
git revert <commit-id>
git push
```

### 7.5 绝对禁止

```powershell
git push --force origin main     # 禁止
git reset --hard                 # 会丢未提交改动，执行前先 git status
```

如果确实需要强推自己的 feature 分支，先问组长，并确认没有别人基于它开发。

---

## 8. 大文件、.gitignore 与 LFS

### 8.1 不要提交的东西

- `build/`、`bin/`、`.vs/`、`*.obj`、`*.exe`、`*.dll`
- 整个 Cocos2d-x 引擎目录（每人本地安装，仓库只记录路径/版本）
- 聊天记录、录屏、几百 MB 的美术源文件
- token、密码、私钥

本仓库的 `.gitignore` 已经覆盖常见项。**提交前一定看 `git status`。**

### 8.2 已经误提交了大文件

```powershell
git rm --cached path/to/bigfile
git commit -m "chore: stop tracking build artifact"
```

如果大文件已经进入历史，清理历史很麻烦，找组长处理；不要自己 `filter-branch`。

### 8.3 什么时候用 Git LFS

单个二进制文件超过 10 MB（例如 PSD、音源、大图集）时，用 Git LFS：

```powershell
git lfs install
git lfs track "Resources/audio/*.wav"
git add .gitattributes
```

课程项目建议：**美术资源先压缩**，能用 PNG/OGG 就不要提交原始工程文件。

---

## 9. 课程贡献记录（答辩要用）

课程组明确说：**保留每位成员的提交记录，作为核查个人贡献的依据**。所以：

1. 每人用自己的 Git 身份提交，不要代提交。
2. 提交信息写清楚模块，别写“update”。
3. 每人至少在自己负责的 2–3 个模块里有提交，不要一个人包办全部。
4. 每周打一个 tag 或发一次周报，记录本周合并了哪些 PR。
5. 答辩前导出贡献统计：

```powershell
git shortlog -sne --all
git log --author="张三" --oneline
```

6. PR 描述里写“我负责的部分 + 验证方式”，截图保存到 `docs/weekly/`。

> 不要为了“好看”伪造提交时间或代提交。助教会结合代码和答辩提问判断。

---

## 10. 常见问题

### Q1：`git push` 报 `rejected (fetch first)`

远程有你本地没有的提交。先同步再推：

```powershell
git pull --rebase
git push
```

### Q2：`fatal: not a git repository`

你不在仓库目录里。`cd` 到 `final_project` 再执行。

### Q3：`Permission denied (publickey)`

SSH 没配好。重新检查公钥是否粘贴、`ssh -T git@github.com` 是否成功；或者临时改用 HTTPS。

### Q4：`filename too long`

Windows 路径长度限制。把仓库放在较短的路径，例如 `D:\work\slay-the-sbire`，不要放在很深的桌面目录。

### Q5：中文文件名显示为 `\344\270\255`

```powershell
git config --global core.quotepath false
```

### Q6：换行符导致整个文件都显示修改

```powershell
git config --global core.autocrlf true
git add --renormalize .
```

### Q7：我不小心在 `main` 上改了代码

```powershell
git switch -c feat/my-work     # 把当前改动带到新分支
git switch main
git restore .                  # 如果 main 还有未提交改动，丢弃
```

### Q8：clone 速度慢

- GitHub 用 SSH 或配置代理；
- 或把仓库镜像到 Gitee，四人从 Gitee 克隆；
- 不要克隆整个 Cocos2d-x 引擎到仓库里。

---

## 11. 命令速查表

| 目的 | 命令 |
|---|---|
| 查看状态 | `git status` |
| 查看改动 | `git diff` |
| 拉取并变基 | `git pull --rebase` |
| 新建并切换分支 | `git switch -c feat/xxx` |
| 切换分支 | `git switch main` |
| 暂存指定文件 | `git add <file>` |
| 提交 | `git commit -m "feat(scope): ..."` |
| 推送并建立跟踪 | `git push -u origin feat/xxx` |
| 查看历史 | `git log --oneline --graph --all` |
| 查看某人的提交 | `git log --author="张三" --oneline` |
| 撤销工作区修改 | `git restore <file>` |
| 取消暂存 | `git restore --staged <file>` |
| 反向提交 | `git revert <commit>` |
| 删除本地分支 | `git branch -d feat/xxx` |
| 删除远程分支 | `git push origin --delete feat/xxx` |

---

## 12. 首次把本仓库推送到远程

本仓库**已经初始化并完成第一次提交**（`chore: initial project skeleton, docs, and verified Cocos2d-x build`），
所以不需要再 `git init`。组长只需要：

```powershell
cd C:\Users\zmy\Desktop\software_engineer\program_design\homework\final_project

# 先确认没有 build/、引擎目录、token 被暂存
git status

# 关联远程仓库（地址换成你们刚建好的空仓库）
git remote add origin git@github.com:yourname/slay-the-sbire.git

# 确保主分支叫 main
git branch -M main

# 首次推送
git push -u origin main
```

如果提示 `remote origin already exists`：

```powershell
git remote set-url origin git@github.com:yourname/slay-the-sbire.git
```

如果远程仓库创建时勾选了 README（不推荐），先拉取再推：

```powershell
git pull --rebase origin main
git push -u origin main
```

然后三位队友：

```powershell
git clone git@github.com:yourname/slay-the-sbire.git
cd slay-the-sbire
git config user.name "李四"
git config user.email "lisi@example.com"
```

> 注意：`git config` 不加 `--global` 只对当前仓库生效；如果这是队友自己的电脑，建议加 `--global`。

### 第一次 30 分钟演练（建议第一晚就做）

1. 每人都 clone 成功。
2. 每人在 `docs/team.md` 的表格里加一行自己的名字/模块。
3. 每人开一条 `docs/team-<name>` 分支，提交，push，开 PR。
4. 组长合并，所有人 `git pull` 看到四个人的名字。
5. 故意制造一次小冲突（两人改同一行），练一次解决流程。

做完这五步，Git 协作就算跑通了。
