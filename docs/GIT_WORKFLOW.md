# NeuMiniOS 版本管理与协作规范

从「拿到代码」到「把改动安全地推上去」的完整流程，以及几条**踩过就会很痛**的约定。

配套文档：

- 环境怎么搭、怎么跑起来 → [SETUP.md](SETUP.md)
- 从零一步步跟做 → [TUTORIAL.md](TUTORIAL.md)
- 四个子系统怎么写的 → [WALKTHROUGH.md](WALKTHROUGH.md)

---

## 1. 仓库信息

| 项目 | 值 |
|---|---|
| 网页地址 | <https://github.com/inset255/NeuMiniOS> |
| SSH 地址 | `git@github.com:inset255/NeuMiniOS.git` |
| 默认分支 | `main`（**唯一长期分支**） |
| 当前版本 | 0.2.0 |

> **优先用 SSH，不要用 HTTPS。** 在部分校园网/家用宽带环境下，`https://github.com`
> 的连接会在传输中被中断，表现为 `Connection was reset` 或长时间无响应；
> 而 SSH 走 22 端口通常是通的。见第 10 节的排错表。

---

## 2. 第一次拿到代码

```bash
# 推荐：SSH（需要先把公钥加到 GitHub 账号设置里）
git clone git@github.com:inset255/NeuMiniOS.git
cd NeuMiniOS

# 如果暂时没有配置 SSH 密钥
git clone https://github.com/inset255/NeuMiniOS.git
```

克隆完先确认能编译、测试能过，再开始改代码：

```bash
make check                       # 单元测试 + 冒烟测试
python3 tests/cli_test.py        # 12 个端到端用例（可选，CI 会跑）
```

验证 SSH 是否配好：

```bash
ssh -T git@github.com
# 期望输出：Hi <你的用户名>! You've successfully authenticated...
```

---

## 3. 什么该入库，什么不该入库

| 入库（会进 Git） | 说明 |
|---|---|
| `src/*.c`、`include/*.h` | 全部源码 |
| `Makefile`、`build.ps1`、`run.ps1` | 构建与启动脚本 |
| `tests/test_neu.c`、`tests/cli_test.py`、`tests/smoke_input.txt` | 测试与输入样本 |
| `README.md`、`HANDOFF.md`、`docs/` | 文档 |
| `.github/workflows/build.yml` | CI 配置 |
| `.vscode/` | 共享的调试与任务配置 |
| `.gitignore`、`.gitattributes` | 仓库自身规则 |

| 不入库（已被 `.gitignore` 排除） | 原因 |
|---|---|
| `.tools/` | 本机临时工具链，**约 562 MB、2 万多个文件**，只有当前这台开发机有 |
| `dist/` | 生成的骨架分发包，产物不是源 |
| `*.o`、`*.d`、`*.obj` | 编译中间产物 |
| `neuromini`、`neuromini.exe` | 编译产物，各平台自己生成 |
| `*.pdb`、`tests/test_neu(.exe)` | 调试符号 / 测试二进制 |
| `tests/.tmp/`、`__pycache__/` | 运行时临时目录 |

> **绝对不要用 `git add -f` 强行把 `.tools/` 或 `dist/` 加进去。**
> 一旦进了提交历史，想彻底清除需要重写整个仓库历史（`git filter-repo`），
> 而且每个克隆过的人都得重新克隆。仓库体积会从 230 KB 直接涨到 500 MB 以上。

判断某个文件是否会被忽略，用：

```bash
git check-ignore -v <路径>     # 打印出是哪条规则命中
git status --short             # 只应看到你真正改过的源码
```

---

## 4. 日常提交流程

`main` 分支**始终保持可编译、测试全绿**。任何改动都走分支：

```bash
# 1. 从最新的 main 开分支
git switch main
git pull
git switch -c feat/timeslice        # 新功能
# 或 git switch -c fix/copy-leak    # 修 bug
# 或 git switch -c docs/setup        # 只改文档

# 2. 改代码，边改边自检（见第 6 节）

# 3. 提交
git add -A
git commit -m "feat(process): 加入时间片轮转调度"

# 4. 推送分支
git push -u origin feat/timeslice
```

推送后到网页上开 Pull Request → 合入 `main`。CI 会自动检查，
红叉就不要合。

小的、只改一个文件的修正（比如错别字）可以直接在 `main` 上提交，不必开分支。

---

## 5. 提交信息怎么写

格式：`<前缀>(<可选范围>): <一句话说明>`

| 前缀 | 用途 | 例子 |
|---|---|---|
| `feat` | 新功能 | `feat(process): 加入时间片轮转调度` |
| `fix` | 修 bug | `fix(fs): 修复 copy 失败时泄漏缓冲区` |
| `docs` | 只改文档 | `docs: 补充 SETUP 的 WSL 排查步骤` |
| `test` | 只改测试 | `test(cli): 增加超长输入行用例` |
| `refactor` | 重构，不改变外部行为 | `refactor(security): 抽出版本检查` |
| `chore` | 杂务：配置、忽略规则、CI | `chore: 添加 GitHub Actions 工作流` |

正文写**为什么改**，而不是重复一遍改了哪里：

```text
fix(fs): 修复 copy 失败时泄漏缓冲区

fs_copy() 在目标槽位已满时提前返回，但此时 src 的临时缓冲已经 malloc
过，没有 free。补一条统一的失败清理路径，与 delete 的处理方式对齐。
```

好处很实际：半年后 `git log --oneline` 一眼能看出某个功能是什么时候、
为什么引入的；`git blame` 定位问题时也不会只看到「update」。中文没问题，
仓库统一 UTF-8。

---

## 6. 提交前必做的自检

**WSL / Linux / Windows 已装 MinGW 与 make：**

```bash
make check                      # 单元测试（152 项断言）+ 冒烟测试
python3 tests/cli_test.py       # CLI 端到端（12 个用例）
make clean                      # 可选：确认构建产物不会被误提交
```

**Windows 原生 MinGW（只有 gcc，没有 make）：**

```powershell
.\build.ps1
python tests\cli_test.py --exe neuromini.exe
```

**当前这台没有 gcc / make 的开发机**（用 `.tools/` 里的临时工具链）：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\.tools\local-build.ps1
python tests\cli_test.py --exe neuromini.exe
```

> 测试没过就提交，等于把问题丢给 CI 和别人。CI 一定会拦下来，
> 但那时你已经浪费了一轮等结果的时间。

---

## 7. 撤销与回退

| 我想… | 命令 | 影响范围 |
|---|---|---|
| 丢弃某个文件未提交的改动 | `git restore src/main.c` | 工作区，不可恢复 |
| 取消已 `add` 但还没 `commit` | `git restore --staged src/main.c` | 暂存区 |
| 撤销**已经推送**的某次提交 | `git revert <hash>` | 新增一条反向提交，安全 |
| 临时存起当前改动去干别的 | `git stash` → `git stash pop` | 工作区 |
| 彻底回退到某次提交 | `git reset --hard <hash>` | **危险**，仅限未推送的本地提交 |

> 已经 `push` 出去的提交**不要**用 `git reset --hard` 再强推，
> 会把别人拉下来的历史搞乱。用 `git revert`，它对协作者友好。

看不明白时先看再动手：

```bash
git log --oneline --graph --all      # 分支与合并全景
git diff                             # 未暂存的改动
git diff --staged                    # 已暂存待提交的改动
git show <hash>                      # 某次提交到底改了什么
```

---

## 8. 换行符：必须 LF（这条最容易踩）

仓库根目录的 `.gitattributes` 写死了：

```gitattributes
* text=auto eol=lf
```

意思是：**仓库里存 LF，检出到工作区也是 LF**，无论你在 Windows 还是 Linux 上。

**为什么不能是 CRLF：** `Makefile` 被转成 CRLF 后，Linux 里 `make` 会报

```text
Makefile:28: *** missing separator.  Stop.
```

这个报错完全不提换行，会让人以为是缩进写错了，实际排查往往要花掉半小时。

因此：

- **不要**把 `core.autocrlf` 设成 `true` 来覆盖本仓库（`.gitattributes` 优先级更高，
  但明确设成 `false` 更省心）
- 如果某天在别的机器上 clone 后 `make` 报上面的错，先查换行：

  ```bash
  file Makefile                    # 应显示 "ASCII text"，若显示 "with CRLF line terminators" 就是它
  git config core.autocrlf         # 应为 false 或空
  ```

---

## 9. CI 做什么

每次 `push` 到 `main` 或向 `main` 发 PR，GitHub 会自动在 Ubuntu 上跑
[.github/workflows/build.yml](../.github/workflows/build.yml)：

| 步骤 | 命令 | 校验内容 |
|---|---|---|
| 编译 | `make all` | 源码能过 `-std=c11 -Wall -Wextra -Wpedantic` |
| 单元测试 | `make test` | `tests/test_neu.c` 的 152 项断言 |
| 冒烟测试 | `make smoke` | 把 `tests/smoke_input.txt` 喂给程序，确认能正常启动退出 |
| CLI 端到端 | `python3 tests/cli_test.py` | 12 个用户视角用例 |

在本地复现整条流水线，就是第 6 节那两条命令。**本地能过，CI 基本就能过**——
两边用的是同一份 `Makefile`，不会出现「我这里好好的」这种偏差。

在网页上能看到每次提交的绿勾/红叉，位置在仓库的 **Actions** 标签页。

---

## 10. 常见报错速查

| 现象 | 原因 | 处理 |
|---|---|---|
| `Permission denied (publickey)` | 本机 SSH 公钥没加到 GitHub 账号 | 加到 <https://github.com/settings/keys>，再用 `ssh -T git@github.com` 验证 |
| `Host key verification failed` | 首次连接未信任 GitHub 主机指纹 | `ssh -o StrictHostKeyChecking=accept-new -T git@github.com` |
| `Could not resolve host` | DNS 问题 | 换网络，或用手机热点试一次 |
| `Connection was reset` / 长时间无响应 | HTTPS 通道被网络干扰 | **改用 SSH**（把 remote 换成 `git@github.com:...`） |
| `Permission to xxx denied to yyy` | 本机凭据属于**另一个 GitHub 账号** | 检查 `cmdkey /list:git:https://github.com`，删掉错的身份后重新授权 |
| `! [rejected] main -> main (fetch first)` | 远端有本地没有的提交 | `git pull --rebase` 后再 `push` |
| `Makefile:28: missing separator` | 文件被转成 CRLF | 见第 8 节 |
| 仓库体积突然暴涨到几百 MB | 误提交了 `.tools/` 或构建产物 | `git rm -r --cached <路径>` 并确认 `.gitignore`，已经推送的需 `git filter-repo` |
| `fatal: not a git repository` | 终端不在仓库目录里 | `cd` 回 `NeuMiniOS` 再操作 |

---

## 11. 交接给下一个人时

```bash
# 他只需要这一条
git clone git@github.com:inset255/NeuMiniOS.git

# 然后照 SETUP.md 装工具链，照本文第 6 节自检
```

`.tools/` 不会跟着仓库走（它是本机专用的），所以对方必须按
[SETUP.md](SETUP.md) 的**路线 B（WSL2 + Ubuntu）**或**路线 C（Windows + MinGW）**
自己装 GCC。这也是课程要求的正式路线。
