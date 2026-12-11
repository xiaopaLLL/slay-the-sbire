# Git 准则

## 1. Commit 规范

- 使用自己的 Git 姓名和邮箱提交，保留每位成员的贡献记录。
- 一次提交只做一项逻辑改动。提交前用 `git status` 和 `git diff --staged` 核对暂存内容。
- 只提交本次相关文件。构建产物、引擎、本机配置和密钥留在本地。
- 提交说明写清改动类别和内容。能明确模块时，加上模块名。

```text
<类型>(<模块>): <具体改动>
```

常用类型有 `feat`（功能）、`fix`（修复）、`docs`（文档）、`test`（测试）和 `refactor`（重构）。

```text
feat(battle): support multiple enemies
fix(core): reject invalid plays without consuming the card
docs(git): clarify commit rules
```

## 2. Branch 规范

### 分支用途

```mermaid
flowchart LR
    A["feat/console-act"] --> B["dev"] --> C["main"]
```

| 分支 | 用途 |
| --- | --- |
| `feat/console-act` | 三人共用的开发分支，日常代码和文档提交都进这里。 |
| `dev` | 保存最新通过验收的阶段版本。每个阶段用标签记录，例如 `v0.1.0`。 |
| `main` | 最终交付，从验收通过的 `dev` 合入。 |

### 当前仓库的整理步骤

以下命令在项目根目录的 CMD 中执行。每次发布阶段版本，由一人更新 `dev`。

#### 第一步：同步现有开发分支

在 `feat/console-act` 上运行 `git status`。如果还有未提交的修改，先用以下命令暂存到本机，包含尚未跟踪的新文件。

```cmd
git stash push -u -m "before syncing shared branch"
```

```cmd
git fetch origin
git merge --ff-only origin/feat/console-act
```

如果提示无法快进，说明本地和远端都有新提交。工作区干净时，用 `git merge origin/feat/console-act` 合并，处理完冲突后继续。

前面用了 `stash` 才执行 `git stash apply`。如果恢复时有冲突，核对文件后解决。按提交准则提交需要保留的改动，再用 `git push origin feat/console-act` 推送。

#### 第二步：功能做完后，推一次 dev

假设功能已经提交到 `feat/console-act` 并推送。同步这条分支后，把功能合入 `dev`。

**已有 `dev`**，执行：

```cmd
git switch dev
git pull --ff-only origin dev
git merge --no-edit feat/console-act
```

**第一次发布，远端还没有 `dev`**，就在 `feat/console-act` 上运行 `git switch -c dev`。

在 `dev` 上完成 Release 构建、两组测试和游戏验收，通过后推送。 [开发环境与验收](../01-环境搭建.md)

```cmd
git push -u origin dev
```

### 日常开发与发布

1. **日常开发**。继续在 `feat/console-act` 提交。开始修改前先同步远端，修改同一文件前和队友确认。
2. **阶段版本**。推送 `dev` 后，可在 `dev` 上给这个版本打标签。标签名按实际版本替换。

   ```cmd
   git tag -a v0.1.0 -m "Verified milestone"
   git push origin v0.1.0
   ```

3. **最终交付**。在 GitHub 用 `dev` 向 `main` 发起 PR，确认交付内容后用普通合并保留原有提交记录。

<details>
<summary>首次交付到 main 时接上仓库历史</summary>

当前 `main` 只有初始 README，与开发分支没有共同祖先。首次向 `main` 发起 PR 前，在已同步的 `dev` 执行以下命令。

```cmd
git fetch origin
git merge --no-edit --allow-unrelated-histories origin/main
```

如果只有 `README.md` 冲突，并且 `main` 的 README 仍只有项目标题，就保留 `dev` 上的完整 README。

```cmd
git restore --ours --worktree -- README.md
git add -- README.md
git commit -m "chore(git): connect main and development history"
```

重新验收并推送 `dev`，再发起 PR。

</details>
