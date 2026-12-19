# Git 准则（早期版本）

> 仓库 README 现在指向 [docs/git/ 下的团队 Git 规范](git/git规范.md)。本页保留早期分支整理步骤，涉及合并与发布时以团队当前计划为准。

## 提交准则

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

## 我们的三个分支

| 分支 | 用途 |
| --- | --- |
| `feat/console-act` | 三人共用的开发分支，日常代码和文档提交都进这里。 |
| `dev` | 保存最新通过验收的阶段版本。每个阶段用标签记录，例如 `v0.1.0`。 |
| `main` | 最终交付，从验收通过的 `dev` 合入。 |

## 现在怎么做

以下命令在项目根目录的 CMD 中执行。三人先约定由一人建立 `dev`，其他成员继续使用 `feat/console-act`。

### 1. 同步现有开发分支

在 `feat/console-act` 上运行 `git status`。如果还有未提交的修改，先用以下命令暂存到本机，包含尚未跟踪的新文件。

```cmd
git stash push -u -m "before syncing shared branch"
```

```cmd
git fetch origin
git merge --ff-only origin/feat/console-act
```

如果提示无法快进，说明本地和远端都有新提交。工作区干净时，用 `git merge origin/feat/console-act` 合并，处理完冲突后继续。

前面用了 `stash` 才执行 `git stash apply`。如果恢复时有冲突，核对文件后解决。按提交准则提交需要保留的改动，再用 `git push origin feat/console-act` 推送。选定一个准备发布的提交，按环境文档完成 Release 构建、两组测试和游戏验收。验收过程中保持本机停在这个提交。 [开发环境与验收](01-环境搭建.md)

### 2. 从验收通过的提交建立 dev

这一步只做一次。当前 `main` 只有初始 README，与开发分支没有共同祖先。确认仍停在第 1 步验收的提交，再执行以下命令，把两段历史接起来。

```cmd
git switch -c dev
git merge --no-edit --allow-unrelated-histories origin/main
```

如果只有 `README.md` 冲突，并且 `main` 的 README 仍只有项目标题，就保留 `dev` 上的完整 README。

```cmd
git restore --ours --worktree -- README.md
git add -- README.md
git commit -m "chore(git): connect main and development history"
```

合并完成后，在 `dev` 上重新验收。通过后执行 `git push -u origin dev`。

## 之后如何发布

1. **日常开发**。继续在 `feat/console-act` 提交。开始修改前先同步远端，修改同一文件前和队友确认。
2. **阶段版本**。同步开发分支并验收本机 `feat/console-act` 的最新提交。验收通过后直接切到 `dev`，合入刚验收的提交。

   ```cmd
   git switch dev
   git pull --ff-only origin dev
   git merge --no-edit feat/console-act
   ```

   合并后重新验收，通过后推送 `dev` 并打标签。标签名按实际版本替换。

   ```cmd
   git push origin dev
   git tag -a v0.1.0 -m "Verified milestone"
   git push origin v0.1.0
   ```

3. **最终交付**。在 GitHub 用 `dev` 向 `main` 发起 PR，确认交付内容后用普通合并保留原有提交记录。
