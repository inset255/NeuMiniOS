# NeuMiniOS 项目交接文档

- 更新时间：**2026-12-07**（第四轮：按官方 Coursework Guide 完成 0.3.0 迁移）
- 项目路径：`D:\operation system\NeuMiniOS`
- 当前版本：**0.3.0**
- 当前阶段：**作业要求的十条命令、四个子系统、两项加分功能全部实现，
  已在 WSL2 Ubuntu + GCC 15.2.0 上完整验证（0 warning / 126 checks / 10 个 CLI 场景 / ASan 干净）**
- 截止时间：**2026-12-16 23:59 CST**

> 分工到人的说明看 [docs/MODULES.md](docs/MODULES.md)；
> 函数级契约看 [docs/INTERFACES.md](docs/INTERFACES.md)；
> 从零跑起来看 [docs/TUTORIAL.md](docs/TUTORIAL.md)。

---

## 1. 一句话总结

**这一轮最重要的事：拿到了官方 Coursework Guide，发现 0.2.0 有五处和作业要求硬冲突，
于是把整个工程迁移到 0.3.0——现在十条命令、Disk Image + 链表、真 fork + exec、
用户/权限、五步引导全部对齐作业说明，并且有 126 项自动测试兜底。**

不是"加功能"，是"改对了方向"。

---

## 2. 这一轮做了什么

| # | 事项 | 说明 |
|---|---|---|
| 1 | 拿到并通读官方 spec | `NeuMiniOS Coursework Guide.pptx`（20 页，S6–S17）+ `Operating Systems [Coursework] - 2026-27.docx`（含评分表） |
| 2 | 迁移接口合同 | 采用 0.3.0 的 6 个头文件；删除废弃的 `neu_image.h/.c`（自造镜像格式不再需要） |
| 3 | 迁移四个子系统实现 | 文件系统改 **64 KB Disk Image + 链表 + 每文件安全字段**；`run` 改 **fork + execl**；安全改 **用户表 + login/protect**；NeuBoot 改 **从 `disk/` 文件夹装载** |
| 4 | CLI 改 `$` 提示符 + 补命令 | 十条命令 + `help`/`exit`/`unprotect` |
| 5 | **修 run 的输出顺序**（本轮新改） | 见第 5 节第 1 条 |
| 6 | **加 worker 长驻程序**（本轮新改） | `disk/worker.c`，让 `plist` / `stop` 有东西可演示 |
| 7 | 重写测试 | `tests/test_neu.c` 适配新接口（126 项）；`tests/cli_test.py` 重写（10 个场景） |
| 8 | 重写文档 | README / MODULES / INTERFACES / HANDOFF |

**0.2.0 的五处偏差（现已全部修正）**

| # | 官方要求 | 0.2.0 | 0.3.0 |
|---|---|---|---|
| 1 | 十条命令（含 `login`/`protect`） | 8 条 | 10 条 + `unprotect` |
| 2 | `run` 必须用 `fork()` | 只建 PCB | `fork` + `execl` + `waitpid` + `kill` |
| 3 | Disk Image + 链表 | 10 槽数组 | 64 KB 一整块内存 + 链表 |
| 4 | 每个文件存安全信息 | 硬编码两个文件名 | `is_protected` / `owner` / `allowed[]` 在 `FileEntry` 里 |
| 5 | 从 Linux 文件夹装载、初始用户 guest | 内存里硬编码演示文件 | `neuboot_init(folder)` 扫目录 + guest |

---

## 3. 验证证据（全部实测，可复现）

环境：**WSL2 Ubuntu + GCC 15.2.0 (Ubuntu 15.2.0-16ubuntu1) + GNU Make 4.4.1 + Python 3.14.4**

| 检查 | 命令 | 结果 |
|---|---|---|
| 编译 | `make clean && make` | **0 error / 0 warning**（`-Wall -Wextra -Wpedantic`，7 个 `.c` + 2 个演示程序） |
| 模块测试 | `make test` | **126 项检查，0 个失败。TEST RESULT: PASS** |
| 端到端 CLI | `python3 tests/cli_test.py` | **10/10 个 CLI 场景通过。CLI RESULT: PASS** |
| 冒烟 | `make smoke` | 退出码 0，十条命令全跑通 |
| 内存 / UB | `-fsanitize=address,undefined` + `detect_leaks=1` | 跑完 126 项，**无任何 sanitizer 报告** |
| 进程清理 | 退出后 `ls /tmp/neu_run_*`、`pgrep worker` | **无残留文件、无残留子进程** |

复现命令：

```bash
cd "/mnt/d/operation system/NeuMiniOS"
make clean && make && make test && make smoke
python3 tests/cli_test.py

gcc -g -std=c11 -Wall -Wextra -Wpedantic -D_POSIX_C_SOURCE=200809L \
    -fsanitize=address,undefined -Iinclude \
    tests/test_neu.c src/common.c src/file_system.c src/neuboot.c \
    src/process.c src/security.c -o /tmp/test_asan && \
ASAN_OPTIONS=detect_leaks=1 /tmp/test_asan
```

---

## 4. 代码结构与四人分工

```text
NeuMiniOS/
├── include/    neu_common.h  file_system.h  security.h  process.h  neuboot.h
├── src/        main.c + common.c（全组） + 四个模块各一个 .c
├── disk/       notes.txt  hello.c  worker.c   ← NeuBoot 装载的文件夹
├── tests/      test_neu.c   smoke_input.txt   cli_test.py
└── docs/       MODULES.md  INTERFACES.md  TUTORIAL.md  SETUP.md
```

| 负责人 | 模块 | 只改这两个文件 |
|---|---|---|
| 组员 1 | 进程管理 | `include/process.h` + `src/process.c` |
| 组员 2 | 文件管理 | `include/file_system.h` + `src/file_system.c` |
| 组员 3 | 安全 | `include/security.h` + `src/security.c` |
| 组员 4 | NeuBoot | `include/neuboot.h` + `src/neuboot.c` |
| 全组 | CLI + 公共 | `src/main.c`、`src/common.c`、`include/neu_common.h` |

（作业说明第 67 行：所有人一起做 CLI，然后每人负责一个子系统。）

---

## 5. 本轮的三个代码改动（除迁移以外）

### 5.1 `run` 的输出顺序（`src/process.c`）

**问题**：fork 之后父进程立刻返回，子进程的输出会跑到下一个 `$` 提示符**后面**；
如果用户紧跟一条 `exit`，子进程被 kill 掉，`Hello World` 直接丢失。

**修法**：`process_create()` 里 fork 之后轮询 `waitpid(pid, &status, WNOHANG)` 10 次
（每次 `nanosleep` 10 ms，共约 100 ms）：

- 子进程提前结束 → 回收槽位、删 `/tmp` 文件，回到"表里没有它"；
- 还活着（worker）→ 留在表里，`plist` / `stop` 能演示。

**效果**：

```text
$ run helloworld
Hello World
[BOOT] Loaded 'helloworld' as PID 1.      ← 不再跑到提示符后面

$ run worker
worker started (pid 185)
[BOOT] Loaded 'worker' as PID 1.
$ plist
1    worker               running   185     ← 长驻的留在表里
```

> 坑：`usleep()` 在 POSIX 2008 里被移除，`-D_POSIX_C_SOURCE=200809L` 下编译不过，
> 必须用 `nanosleep()`（`#include <time.h>`）。

### 5.2 新增 `disk/worker.c`

`helloworld` 秒退，`plist` 永远是空的、`stop` 没东西可停。
`worker` 打印一行后 `sleep(30)`，专门用来演示 `plist` / `stop`。
`make` 会自动把 `disk/hello.c` 和 `disk/worker.c` 编成可执行文件放进 `disk/`。

### 5.3 S10 第 4 步改成"真的设置"，不只是打印

**问题（组员审查时发现）**：`neuboot_init()` 第 4 步原来只是
`printf("...logged in as %s", security_current_user())`——
也就是说，**"设置用户为 guest"这个动作其实没发生在引导器里**，
它依赖 `security_init()` 默认值恰好是 guest。默认值一改，第 4 步会**静默失效**，
和 S10 "Set the logged-in user to guest" 对不上。

**修法**：安全模块新增一个**不带参数**的引导专用接口：

```c
int security_set_boot_user(void);   /* 固定只能设成 guest */
```

`neuboot_init()` 第 4 步调用它并检查返回值；失败就 `fs_shutdown()` 回滚并中止启动。

**为什么不直接写 `security_set_user("guest")`？**
带参数就意味着任何人都能传 `"root"` 免密提权，安全模块会形同虚设。
固定成 guest、不给参数，就把"引导阶段的合法动作"和"非法提权"从接口上区分开了。

**怎么证明它真生效**：`make test` 里加了一段——

```c
login("root","root") → 当前用户是 root
security_set_boot_user() → 当前用户回到 guest
```

不是靠"默认值碰巧对"，而是靠断言。

### 5.4 变更归属：谁的文件被谁动过（要通知谁）

> 每个模块由一个人负责（见 [docs/MODULES.md](docs/MODULES.md)）。
> 动了别人负责的文件，**必须当面/群里说一声**——Task 2 是个人评分，
> 他要是解释不了自己那个文件，代码再对也拿不到分。

| 文件 | 归属 | 动过它的事 | 需要谁 review |
|---|---|---|---|
| `include/security.h` `src/security.c` | 组员 3 · 安全 | 新增 `security_set_boot_user()`（无参数） | 组员 3 |
| `src/neuboot.c` | 组员 4 · NeuBoot | S10 第 4 步改为显式调用上面的接口 | 组员 4 |
| `src/process.c` | 组员 1 · 进程管理 | `fork` 后轮询 `waitpid` 约 100 ms，修 `Hello World` 输出顺序 | 组员 1 |
| `disk/worker.c`、`Makefile` | 组员 1 · 进程管理 | 新增长驻演示程序 + 编译规则 | 组员 1 |
| `src/file_system.c` | 组员 2 · 文件管理 | 0.3.0 迁移时整体替换（不是他写的） | **组员 2 必须自己读一遍** |
| `src/main.c` `src/common.c` | 全组 | CLI 与公共代码 | 全体 |
| `tests/*` `docs/*` | 全组 | 测试与文档 | 全体 |

> ⚠️ 0.3.0 迁移把 `src/*.c` 全部换成了新版本。**下面四个人每人都要"认领"
> 并读透自己那个文件**，否则 Meeting 1 的「Progress and Individual Contribution（40%）」
> 和 Meeting 2 的「Code Explanation（30%）」都拿不到分。

---

## 6. 关键设计决策（面谈会被问）

| 决策 | 理由 |
|---|---|
| **Disk Image 用一整块 64 KB 内存** | Guide S8 原文要求；比"每个文件各自 malloc"更像真实 OS，也能演示"磁盘满" |
| **文件用链表而不是数组** | Guide S8 要求"linked list of all the files, each entry points to where the content is" |
| **删除后字节留空洞，靠压实回收** | 链表节点删了，但 Disk Image 里那块字节要等下一个 `fs_add` 触发压实才能复用；不压实会很快耗尽 64 KB |
| **副本继承保护设置** | 否则 `copy 受保护文件 新名字` 就成了绕过权限的后门 |
| **`process.c` 不认识文件系统** | 它只吃"内存里的程序字节"，由 NeuBoot 递过来；换实现不影响它，也能单独测试 |
| **`security_check()` 是唯一授权入口** | 只在 CLI 判断的话，将来多一个调用方就绕过去了 |
| **`security_set_boot_user()` 不带参数** | S10 第 4 步必须由引导器**主动执行**；但带参数就等于开放免密提权。固定成 guest 最安全 |
| **执行前 `chmod 0700`** | `fopen` 建的文件默认没有 `x` 位，`execl` 会返回 `EACCES` |
| **fork 前 `fflush(stdout)`** | 子进程会复制父进程的 stdout 缓冲区，不刷新会重复打印 |
| **`-D_POSIX_C_SOURCE=200809L`** | `-std=c11` 下 glibc 隐藏 `fork`/`kill`/`opendir`；用 `-std=gnu11` 是 GNU 方言，不推荐 |

---

## 7. 还没做的（按优先级）

1. **演示视频**（`.mp4`，≤15 分钟，**四个人都要出镜**）—— 硬性交付①，
   必须拍到：启动五步、十条命令、两个加分项。
2. **打包 zip**（全部 `.c` / `.h` + 视频）—— 硬性交付②。
   提交包**不要**带 `src/*.o`、`src/*.d`、`neuromini`、`disk/helloworld`、`disk/worker`。
3. 加分项还差三个（当前 2/5）：
   - 命令历史（↑ 翻上一条）：`termios` 原始模式，中等工作量
   - 进程链表代替数组：改 `process.c` 内部，接口不变，中等
   - 目录层级 `cd` / `mkdir`：文件系统要重构，工作量大
4. 面谈准备：每人要能讲自己那一个 `.c`（[docs/MODULES.md](docs/MODULES.md) 每节末尾有自测清单）。

---

## 8. 踩过的坑（给下一个人省时间）

| 现象 | 原因 | 解法 |
|---|---|---|
| `implicit declaration of 'kill'/'fork'/'opendir'` | `-std=c11` 隐藏 POSIX | 加 `-D_POSIX_C_SOURCE=200809L` |
| `implicit declaration of 'usleep'` | POSIX 2008 移除了 `usleep` | 用 `nanosleep`（`<time.h>`） |
| `make: No rule to make target 'disk/helloworld'` | 源文件名和产物名不同（`hello.c`→`helloworld`） | 用显式规则，不能用 `disk/%: disk/%.c` |
| `Hello World` 跑到提示符后面 / 丢失 | 父进程没等子进程 | fork 后轮询 `waitpid` 约 100 ms（见 5.1） |
| `execl` 返回 `EACCES` | `/tmp` 文件没有执行权限 | `chmod(path, 0700)` |
| 提示符重复打印两次 | fork 前没 `fflush(stdout)` | `fflush` 后再 `fork` |
| 连跑 5 次就"表满" | 没回收僵尸进程 | `waitpid(..., WNOHANG)` |
| 反复 copy/delete 后 64 KB 耗尽 | 没做压实 | `fs_add` 时触发 `fs_compact` |
| `read of size 1 at address ...` (ASan) | `fs_copy` 里跨 `fs_add` 持有 `->data` | 先拷到临时缓冲再 `fs_add` |
| Makefile 报 `missing separator` | recipe 行被改成空格 | 必须 TAB 开头 |

---

## 9. 接手检查清单

- [ ] `wsl` 进入 Ubuntu，`cd "/mnt/d/operation system/NeuMiniOS"`
- [ ] `make clean && make` → 0 warning
- [ ] `make test` → `126 项检查，0 个失败。TEST RESULT: PASS`
- [ ] `python3 tests/cli_test.py` → `10/10`
- [ ] `./neuromini` → 看到五步启动信息，`$` 提示符
- [ ] `run helloworld` → 打印 `Hello World`
- [ ] `run worker` + `plist` + `stop 1` → 进程表能增能减
- [ ] `login root root` + `protect notes.txt alice` → 权限生效
- [ ] 读一遍 [docs/MODULES.md](docs/MODULES.md)，确认自己那块的边界
- [ ] 确认视频分工（四个人谁拍哪一段）

---

## 10. 结论

**代码层面已经对齐作业要求，并且有自动测试兜底。**

剩下的风险都在"交付形式"上，不在实现上：

1. 视频没录 → Task 1 直接缺一件
2. 打包不对（带了编译产物 / 少了 `.h`）→ 可能被判无效
3. 面谈讲不清自己那块 → Task 2 拿不到分

所以下一步不是继续写代码，是：**录视频 → 打包 → 四人各练一遍自己的讲解**。
