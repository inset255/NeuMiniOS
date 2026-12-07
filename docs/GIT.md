# NeuMiniOS · Git 协作总则

> **这份文档只管 Git。** 编译运行看 [SETUP.md](SETUP.md)，模块分工看 [MODULES.md](MODULES.md)，
> 接口合同看 [INTERFACES.md](INTERFACES.md)，答辩准备看 [REVIEW1-NeuBoot.md](REVIEW1-NeuBoot.md)。
>
> 原来的 `GIT_WORKFLOW.md`（单人操作）和 `COLLABORATION.md`（多人协作）已合并到本文，
> 只保留这一份，避免规则冲突。

---

## 目录

1. [仓库信息](#1-仓库信息)
2. [一次性准备](#2-一次性准备每个成员只做一次)
3. [心智模型：三句话](#3-心智模型三句话)
4. [日常六步](#4-日常六步)
5. [提交信息规范](#5-提交信息规范)
6. [什么该入库、什么不该入库](#6-什么该入库什么不该入库)
7. [冲突处理](#7-冲突处理)
8. [撤销与回退（危险度分级）](#8-撤销与回退危险度分级)
9. [本项目专属规则](#9-本项目专属规则必须遵守)
10. [分支与 PR](#10-分支与-pr)
11. [CI](#11-ci)
12. [报错速查](#12-报错速查)
13. [截止前检查清单](#13-截止前检查清单)
14. [一屏速查](#14-一屏速查)
15. [用这份文档开新对话](#15-用这份文档开新对话)

---

## 1. 仓库信息

| 项 | 值 |
|---|---|
| 远端（SSH，推荐） | `git@github.com:inset255/NeuMiniOS.git` |
| 远端（HTTPS） | `https://github.com/inset255/NeuMiniOS.git` |
| 默认分支 | `main` |
| 成员规模 | 4 人（一人一个子系统 + 共写 CLI） |
| CI | GitHub Actions：`.github/workflows/build.yml` |
| 本地路径（这台机器） | `D:\operation system\NeuMiniOS` → WSL 里是 `/mnt/d/operation system/NeuMiniOS` |

> **为什么推荐 SSH**：部分网络环境下 HTTPS 会在传输中被中断（`RPC failed` / `early EOF`）。
> SSH 只要配一次公钥，之后不用输密码。

---

## 2. 一次性准备（每个成员只做一次）

### 2.1 克隆

```bash
cd ~                      # 或你想放的位置
git clone git@github.com:inset255/NeuMiniOS.git
cd NeuMiniOS
```

`git clone` 只在**第一次**用。以后再同步用 `git pull`。

### 2.2 配置身份（提交记录里显示的名字）

```bash
git config --global user.name  "你的名字"
git config --global user.email "你的 GitHub 邮箱"
```

> 没配的后果：提交记录全是乱码或 `unknown`，**个人贡献无法统计**——
> 而 Task 2 是个人评分，这个很重要。

### 2.3 生成 SSH 密钥（如果还没有）

```bash
ssh-keygen -t ed25519 -C "你的邮箱"      # 一路回车即可
cat ~/.ssh/id_ed25519.pub                # 复制这一整行
```

把公钥贴到 <https://github.com/settings/keys> → New SSH key。

### 2.4 验证

```bash
ssh -T git@github.com
# 期望：Hi <用户名>! You've successfully authenticated...
```

### 2.5 仓库所有者：把队友加进来

GitHub 仓库 → **Settings → Collaborators → Add people**，输入队友的 GitHub 用户名。
不加的话，队友 `push` 会被拒绝（403）。

---

## 3. 心智模型：三句话

1. **本地仓库 ≠ 远端仓库。** 你改的是本地；`push` 才"发布"给全组。
2. **commit 是快照，不是"保存文件"。** 它记录"这一堆改动 = 一个可解释的步骤"。
3. **`main` 是大家的共同真理。** 谁都能改，但改之前必须 `pull`，改完必须让 CI 绿。

```
你的电脑                     GitHub
┌──────────┐   push  ───►  ┌──────────┐
│ 工作区    │               │          │
│ 暂存区    │   pull  ◄───  │   main   │
│ 本地提交  │               │          │
└──────────┘               └──────────┘
```

---

## 4. 日常六步

```bash
# ① 开工第一件事：同步（永远先做这个）
git switch main
git pull --rebase

# ② 开自己的分支（不要直接在 main 上改）
git switch -c feature/neu-xxx

# ③ 改代码……

# ④ 提交前自检（见第 9.4 节，必须过）
make clean && make && make test

# ⑤ 提交（小步多次，一个提交只做一件事）
git add -A
git commit -m "feat(xxx): 一句话说清改了什么"

# ⑥ 推送
git push -u origin feature/neu-xxx        # 第一次
git push                                   # 之后

# ⑦ 网页开 PR → CI 绿 → 合并到 main
```

**为什么必须先 `pull`**：远端可能已经有别人的提交。你基于旧的 `main` 改，
推上去要么被拒绝，要么合并时冲突。

---

## 5. 提交信息规范

### 5.1 格式

```text
<type>(<scope>): <一句话，动词开头，不带句号>

<可选：为什么这么改、影响什么>
<可选：验证方式>

<可选：提交时间>
```

### 5.2 type

| type | 用途 |
|---|---|
| `feat` | 新功能（新命令、新接口） |
| `fix` | 修 bug |
| `refactor` | 不改行为的重构 |
| `docs` | 只改文档 |
| `test` | 只改测试 |
| `build` | Makefile / CI / 依赖 |
| `chore` | 杂活、格式化 |

### 5.3 本项目真实例子

```text
fix(boot): S10 第 4 步改为显式设置 guest，不再依赖 security_init 默认值
refactor(process): 采用组员 1 的 process.c 作为提交版本
docs(review): 扩写 Review 1 答辩手册（NeuBoot / Student 4）
```

### 5.4 三个硬要求

1. **一个提交只做一件事。** "改了 process.c + 顺手改文档 + 又删了个文件" → 拆成 3 个提交。
2. **标题 ≤ 60 字符**，细节放正文。
3. **改了别人的模块，正文里写清楚**（见第 9.2 节）。

---

## 6. 什么该入库、什么不该入库

### 6.1 必须提交

| 路径 | 说明 |
|---|---|
| `src/*.c`、`include/*.h` | 全部源码 |
| `disk/notes.txt`、`disk/hello.c`、`disk/worker.c` | NeuBoot 装载用的素材 |
| `Makefile` | 构建脚本 |
| `README.md`、`HANDOFF.md`、`docs/` | 文档 |
| `tests/` | 测试与输入样本 |
| `.github/workflows/` | CI |
| `.gitignore`、`.gitattributes` | 仓库规则 |
| `run.ps1` | Windows 下的 WSL 启动器 |

### 6.2 禁止提交（已在 `.gitignore`）

| 路径 | 为什么 |
|---|---|
| `neuromini`、`neuromini.exe`、`*.pdb` | 编译产物，每台机器自己生成 |
| `src/*.o`、`src/*.d`、`*.obj` | 编译中间文件 |
| `disk/helloworld`、`disk/worker` | `make` 从 `disk/*.c` 生成 |
| `tests/test_neu`、`tests/test_neu.exe` | 测试二进制 |
| `.tools/` | 本机临时工具链（**500 MB+、2 万多个文件**） |
| `dist/` | 生成的骨架分发 zip |
| `tests/.tmp/`、`__pycache__/` | 运行时临时目录 |

> ⚠️ **绝对不要 `git add -f` 强行加 `.tools/` 或 `dist/`。**
> 一旦进了历史，要彻底清除得重写整个仓库历史（`git filter-repo`），
> 而且每个克隆过的人都得重新克隆。仓库会从 200 KB 涨到 500 MB+。

### 6.3 检查边缘情况

```bash
git status --ignored | head -20      # 看看那些"被忽略"的是不是真的该忽略
git ls-files | wc -l                 # 仓库里到底有多少文件
git ls-files .tools dist             # 应该输出为空
```

---

## 7. 冲突处理

### 7.1 只有一种情况会冲突

**两个人改了同一个文件的同一片区域**，Git 无法自动合并。

改了不同文件、或同一文件的不同区域 → Git 自动合并，不会冲突。

### 7.2 冲突长什么样

```text
<<<<<<< HEAD
    你的版本
=======
    别人的版本
>>>>>>> origin/main
```

### 7.3 解决步骤

```bash
git pull --rebase              # 或 git merge
# 出现 CONFLICT
git status                     # 列出冲突文件

# 用编辑器打开冲突文件，手工合并成"你真正想要的最终版本"
# 把 <<<<<<<  =======  >>>>>>> 这三行标记全部删掉

make clean && make && make test   # 改完必须验证！

git add <冲突文件>
git rebase --continue          # 如果是 rebase
# 或 git commit                # 如果是 merge
```

### 7.4 想放弃重来

```bash
git rebase --abort             # 回到 rebase 之前
git merge --abort              # 回到 merge 之前
```

### 7.5 怎么预防（最重要）

1. **谁的文件归谁**（见 [MODULES.md](MODULES.md)）——四个人几乎不会碰同一个 `.c`。
2. **每天开工先 `pull --rebase`**。
3. **动别人的文件前，先在群里说。**
4. `main` 上只放能编译的代码，避免所有人都去改同一行为修 bug。

### 7.6 远端提示 "fetch first / rejected"

```text
! [rejected] main -> main (fetch first)
```

说明远端有你没有的提交。**正确做法**：

```bash
git fetch origin
git log --oneline HEAD..origin/main     # 看别人多了什么
git rebase origin/main                  # 把你的提交接到它后面
git push origin main
```

> 本项目真实遇到过：别人通过 PR 合并了 `security-docs` 分支，
> 本地推送被拒，`git rebase origin/main` 后干净推送。

---

## 8. 撤销与回退（危险度分级）

| 我想… | 命令 | 危险度 | 说明 |
|---|---|---|---|
| 丢弃某文件未提交的改动 | `git restore src/main.c` | ⚠️ 不可恢复 | 工作区改动直接没了 |
| 把 `git add` 撤销（保留改动） | `git restore --staged src/main.c` | ✅ 安全 | 变回未暂存 |
| 撤销**已推送**的提交 | `git revert <hash>` | ✅ 安全 | 新增一条反向提交 |
| 临时存起去干别的 | `git stash` → `git stash pop` | ✅ 安全 | 工作区存起来 |
| 回退到某次提交 | `git reset --hard <hash>` | 🔴 **危险** | 只对**未推送**的本地提交用 |
| 查看历史（找回误删） | `git reflog` | ✅ 安全 | 最近 90 天都能找回来 |
| 恢复误删的文件 | `git restore <file>` | ✅ | 提交过就能恢复 |

**记不住就记住这一条**：`git reflog` 能救回几乎一切本地操作。

---

## 9. 本项目专属规则（必须遵守）

### 9.1 谁改哪个文件

| 负责人 | 只改这两个文件 |
|---|---|
| 组员 1 | `include/process.h` + `src/process.c` |
| 组员 2 | `include/file_system.h` + `src/file_system.c` |
| 组员 3 | `include/security.h` + `src/security.c` |
| 组员 4 | `include/neuboot.h` + `src/neuboot.c` |
| 全组 | `src/main.c`、`src/common.c`、`include/neu_common.h`、`Makefile`、`tests/`、`docs/` |

### 9.2 动了别人的文件 → 必须通知

Task 2 是**个人评分**，队友得解释自己那个文件。所以：

```text
改动别人负责的文件 → 群里说清楚：改了哪行、为什么、他需要 review 什么
```

通知模板：

> 我动了你的 `src/process.c`：`fork` 后父进程轮询 `waitpid(WNOHANG)` 约 100 ms，
> 让秒退程序的输出先打印。麻烦 review 一下，面谈可能问「为什么父进程要等」。

### 9.3 改接口签名 = 全组一起改

- 改 `include/*.h` 里的函数签名 → 群里先说，全组同步改 + 更新 [INTERFACES.md](INTERFACES.md)。
- **新增**函数（不改已有签名）也要说，因为调用方可能不知道。
- 已经有过一次：S10 第 4 步新增 `security_set_boot_user()`（安全模块提供，引导器调用）。

### 9.4 提交前必跑

```bash
make clean && make          # 必须 0 warning
make test                   # 必须 126 项全过
python3 tests/cli_test.py   # 必须 10/10（WSL 里跑）
```

CI 跑的就是这三条 + `make smoke`。**本地过不了就别推**。

### 9.5 换行符必须 LF

`.gitattributes` 已经规定：

```text
* text=auto eol=lf
```

Windows 上编辑过的文件如果变成 CRLF，Linux 上可能出现
`bad interpreter` 或 Makefile 报错。改完用：

```bash
file src/*.c | grep CRLF        # 应该没有输出
git config core.autocrlf false  # Windows 上建议关掉自动转换
```

### 9.6 不要提交编译产物

```bash
make clean                  # 提交前清一次
git status --short          # 确认没有 .o / .d / 二进制
```

---

## 10. 分支与 PR

### 10.1 分支命名

```text
feature/<你的模块>-<做什么>     feature/boot-subdirs
fix/<修什么>                   fix/copy-leak
docs/<改哪份文档>               docs/review1-notes
```

### 10.2 建议开启的保护

GitHub → Settings → Branches → Add branch protection rule：

- Branch name pattern: `main`
- ✅ Require a pull request before merging
- ✅ Require status checks to pass（选 `build`）

这样**没人能直接推坏 `main`**，且每次合并都必须 CI 绿。

### 10.3 PR 流程

1. 推分支：`git push -u origin feature/xxx`
2. 网页点 **Compare & pull request**
3. 标题同提交规范，描述里写：改了什么 / 为什么 / 怎么验证
4. 等 CI 绿（约 1 分钟）
5. **Squash and merge**（本项目习惯：一个 PR 一个提交，历史干净）
6. 本地 `git switch main && git pull --rebase`

### 10.4 小团队也可以直接推 main

如果赶时间、且 `main` 没开保护，直接 `git push origin main` 也行，
但**必须先 `pull --rebase`**，且本地三条自检必须过。

---

## 11. CI

`.github/workflows/build.yml`，每次 push 到 `main` 或 PR 都会跑（ubuntu-latest）：

| 步骤 | 命令 | 检查什么 |
|---|---|---|
| 编译 | `make all` | 源码能过 `-std=c11 -Wall -Wextra -Wpedantic` |
| 单元测试 | `make test` | 126 项检查 |
| 冒烟测试 | `make smoke` | 用 `tests/smoke_input.txt` 跑一遍 |
| 端到端 | `python3 tests/cli_test.py` | 10 个用户视角场景 |

**红了怎么办**：点开日志看是哪一步，本地复现同一条命令修好再推。
本地和 CI 用同一份 `Makefile`，不会出现"我这里好好的"。

---

## 12. 报错速查

| 报错 | 原因 | 解决 |
|---|---|---|
| `Permission denied (publickey)` | SSH 公钥没加到 GitHub | 把 `~/.ssh/id_ed25519.pub` 贴到 GitHub → SSH keys |
| `remote: Permission denied ... 403` | 不是仓库协作者 | 让所有者把你加进 Collaborators |
| `! [rejected] ... (fetch first)` | 远端有你没有的提交 | `git fetch && git rebase origin/main` 再 push |
| `fatal: refusing to merge unrelated histories` | 克隆了两个不同仓库 | `git pull --allow-unrelated-histories`（谨慎） |
| `detached HEAD` | 检出到了某个提交而不是分支 | `git switch -c 新分支名` 把当前状态变成分支 |
| `fatal: no upstream branch` | 第一次推没加 `-u` | `git push -u origin <分支名>` |
| `fatal: not a git repository` | 不在仓库目录 | `cd` 到有 `.git` 的目录 |
| `error: Your local changes would be overwritten` | 有未提交改动挡住 pull | 先 `git stash`，pull 后 `git stash pop` |
| `CONFLICT (content)` | 两人改了同一区域 | 见第 7.3 节 |
| `warning: CRLF will be replaced by LF` | 换行符 | 见第 9.5 节；`git add --renormalize .` |
| `fatal: remote origin already exists` | 重复加 remote | `git remote set-url origin <新地址>` |
| `RPC failed / early EOF` | HTTPS 大传输中断 | 换 SSH 协议（第 2.3 节） |
| `file is too large`（>100 MB） | 传了不该传的东西 | 见第 6.2 节；已提交的用 `git filter-repo` 清理 |
| 误删文件想找回 | — | `git restore <file>`；找不到就 `git reflog` |
| push 了不该推的内容 | — | 立刻 `git revert`（不要 `reset --hard` 后强推） |
| `make: command not found` | 不在 WSL 里 | 先 `wsl`（本项目只能 Linux 跑） |

---

## 13. 截止前检查清单

```text
[ ] git status 干净（没有未提交的改动）
[ ] git log --oneline -5   能说清最近几次提交干了什么
[ ] 本地 make clean && make && make test 全过
[ ] python3 tests/cli_test.py 10/10
[ ] 远端 main 是最新的（git pull --rebase 无冲突）
[ ] CI 最后一次运行是绿的
[ ] 没有误提交 .o / 可执行文件 / .tools
[ ] 演示视频（.mp4）已录好并放进提交包（不一定要进 git）
[ ] 四个人都能在 git log 里看到自己的提交（贡献证据）
```

---

## 14. 一屏速查

```bash
# 同步
git switch main && git pull --rebase

# 开分支
git switch -c feature/xxx

# 看状态 / 差异
git status
git diff                    # 未暂存
git diff --staged           # 已暂存

# 提交
git add -A
git commit -m "feat(xxx): ..."

# 推送
git push                    # 已有 upstream
git push -u origin <分支>   # 第一次

# 救火
git restore <file>          # 丢弃单个文件改动
git restore --staged <file> # 撤销 add
git revert <hash>           # 撤销已推送的提交
git reflog                  # 找回几乎一切

# 本项目提交前
make clean && make && make test && python3 tests/cli_test.py
```

---

## 15. 用这份文档开新对话

要跟 AI / 新队友讲清 git 相关的背景时，把这句放在最前面：

> 我在做 NeuMiniOS（UWE 操作系统课程大作业，4 人团队，Python 无关，纯 C + Linux）。
> 仓库：`git@github.com:inset255/NeuMiniOS.git`，主分支 `main`，CI 是 GitHub Actions。
> **我只想聊 Git 操作和协作流程**：分支、提交、冲突、回退、PR、CI 红了怎么办、
> 什么该入库。**不要聊课业内容、不要改代码**。
> 团队规则见仓库里的 `docs/GIT.md`（也就是本文）。

这样 AI 就不会把"学习计划 / 答辩准备 / 模块实现"混进来。

---

## 附：本项目提交历史（示例格式）

```text
1c57f98  docs(review): 扩写 Review 1 答辩手册（NeuBoot / Student 4）
a3a19d1  refactor(process): 采用组员 1 的 process.c 作为提交版本
df8f041  fix(boot): S10 第 4 步改为显式设置 guest，不再依赖 security_init 默认值
6dd721e  Merge pull request #1 from inset255/security-docs
66b0b06  docs: 新增启动速查（QUICKSTART.md）
40d9d11  refactor!: 按官方 Coursework Guide 迁移到 0.3.0
```

**看出规律了吗**：类型前缀 + 范围 + 一句人话；合并提交（Merge pull request）保持原样。
