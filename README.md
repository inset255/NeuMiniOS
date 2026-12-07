# NeuMiniOS

[![build](https://github.com/inset255/NeuMiniOS/actions/workflows/build.yml/badge.svg)](https://github.com/inset255/NeuMiniOS/actions/workflows/build.yml)

UWE **Operating Systems 2026-27** 课程大作业：用 C 写一个跑在 Linux Host OS 上的迷你操作系统
**NeuMiniOS**。当前版本 **0.3.0**，已完成作业要求的十条命令、四个子系统和两项加分功能。

> 截止：**2026-12-16 23:59 CST**（不接受 48 小时迟交）
> 交付：一个 zip，内含全部 `.c` / `.h` + 演示视频（`.mp4`，≤15 分钟，四人出镜）

---

## 1. 对着作业要求看

| 作业要求（原文出处） | 本项目的做法 | 状态 |
|---|---|---|
| S6 提示符用 `$` | `printf("$ ")` | ✅ |
| S7 每条 `run` 用 `fork()` 起子进程 | `process.c`：`fork` + `execl` + `waitpid` + `kill` | ✅ |
| S7 最多 5 个进程、唯一 ID、数组管理 | `NEU_MAX_PROCESSES 5`，`table[]` | ✅ |
| S8 一整块内存当 **Disk Image** | `NEU_DISK_SIZE` = 64 KB，一次 `malloc` | ✅ |
| S8 用**链表**记录文件、指针指向内容 | `FileEntry.next` + `file_head` | ✅ |
| S8 每个文件存**安全信息** | `is_protected` / `owner` / `allowed[]` | ✅ |
| S8 `run` 把程序从 Disk Image 抽出到 Linux 并设权限 | 写 `/tmp/neu_run_<id>` + `chmod 0700` | ✅ |
| S9 `login`：用户表 + 记住当前用户 | `security.c` 用户表，初始 **guest** | ✅ |
| S9 `protect`：root 专用、可重复授权 | `security_protect` → `fs_protect` 追加白名单 | ✅ |
| S10 五步引导 + 初始用户 guest | `neuboot_init()` 五步，逐条打印 | ✅ |
| S11 十条命令 | `main.c` 全部接上（另有 `unprotect`） | ✅ |
| S17 加分：启动信息 | 装载文件、Disk Image 大小、五个步骤 | ✅ |
| S17 加分：`unprotect` | `unprotect <file>`（root 专用） | ✅ |
| S17 加分：命令历史 / 进程链表 / 目录层级 | 未做 | ❌ |
| 编译零警告 | `-Wall -Wextra -Wpedantic` → 0 warning | ✅ |

---

## 2. 快速开始（WSL2 / Ubuntu）

```bash
cd "/mnt/d/operation system/NeuMiniOS"
make            # 编译 neuromini + disk/helloworld + disk/worker
./neuromini     # 默认从 ./disk 装载文件
```

> **在 Windows PowerShell 里？** 别敲上面那三行（`/mnt/d` 是 WSL 的路径，
> Windows 里也没有 `make`）。用下面任意一条：
>
> ```powershell
> .\run.ps1                                                    # 一键：进 WSL → make → 运行
> wsl -d Ubuntu --cd "D:\operation system\NeuMiniOS" ./neuromini   # 一行直达，不重新编译
> ```

看到这样的启动过程就对了：

```text
NeuMiniOS 0.3.0
Type 'help' for commands.
[BOOT] 1. creating the Disk Image in memory (65536 bytes)
[BOOT] 2. loading files from 'disk'
[BOOT]    loaded hello.c             528 bytes  data
[BOOT]    loaded helloworld        17360 bytes  program
[BOOT]    loaded notes.txt           266 bytes  data
[BOOT]    loaded worker            19512 bytes  program
[BOOT]    loaded worker.c            858 bytes  data
[BOOT] 3. file list built: 5 file(s), 38524 of 65536 bytes used
[BOOT] 4. logged in as guest
[BOOT] 5. starting the CLI

$
```

`NeuBoot` 的装载文件夹可以自己指定：`./neuromini /path/to/folder`。

> **只能跑在 Linux / WSL 上**：`fork`、`execl`、`opendir` 都是 POSIX 系统调用，
> Windows 原生没有它们，所以本项目**没有** Windows 构建脚本。

只需要把程序跑起来看效果？看 **[docs/QUICKSTART.md](docs/QUICKSTART.md)**（一页纸：三种启动方式 + 演示流程 + 排错表）。

环境没有装好？看 [docs/TUTORIAL.md](docs/TUTORIAL.md)（从零装 WSL → 编译 → 跑通）。

---

## 3. 十条命令

### 文件管理

| 命令 | 作用 | 示例输出 |
|---|---|---|
| `list` | 列出 Disk Image 里的文件 | `NAME  SIZE  TYPE` 三列 |
| `view <file>` | 看文件内容 | 文本原样；二进制打印 `(binary file, N bytes)` + 十六进制 |
| `delete <file>` | 从 Disk Image 删除 | `Deleted 'x'.` |
| `copy <file> <new>` | 复制 | `Copied 'a' to 'b'.` |
| `rename <file> <new>` | 改名 | `Renamed 'a' to 'b'.` |

### 进程管理

| 命令 | 作用 | 示例输出 |
|---|---|---|
| `run <file>` | **fork 出子进程执行程序** | `Hello World` / `worker started (pid 123)` |
| `plist` | 列出正在运行的进程 | `ID  NAME  STATE  LINUX PID` |
| `stop <id>` | 停止一个进程 | 再 `plist` 就看不到它了 |

### 安全

| 命令 | 作用 | 示例输出 |
|---|---|---|
| `login <user> <password>` | 登录（成功会顶掉前一个人） | `Logged in as root` |
| `protect <file> <user>` | 只允许该用户使用（**root 专用**） | `'alice' may now view and run 'notes.txt'.` |
| `unprotect <file>` | 撤销保护（**root 专用**，加分项） | `'notes.txt' is no longer protected.` |

演示账号（写死在 `security.c` 里，只用于演示）：

```text
guest / guest      ← 开机默认
root  / root       ← 唯一能用 protect / unprotect 的用户
alice / 1234
```

---

## 4. 目录结构

```text
NeuMiniOS/
├── Makefile              # all / test / smoke / check / run / clean
├── README.md
├── HANDOFF.md            # 交接：改了什么、验证到什么程度、还差什么
├── docs/
│   ├── QUICKSTART.md     # 启动速查：三种启动方式、演示流程、排错表
│   ├── MODULES.md        # 四个模块的分工、边界、各自的自测清单
│   ├── INTERFACES.md     # 接口合同：状态码/所有权/权限矩阵/每个函数的契约
│   ├── TUTORIAL.md       # 从零开始：装 WSL → 编译 → 运行 → 演示
│   ├── SETUP.md          # 环境搭建速查 + 排错表
│   ├── GIT_WORKFLOW.md   # 版本管理：分支、提交规范、回退、换行约定、CI
│   ├── COLLABORATION.md  # 多人协作：加协作者、PR、冲突处理、贡献统计
│   └── REVIEW1-NeuBoot.md # Review 1 准备：NeuBoot 问答稿（Student 4）
├── include/              # 6 个头文件（4 个模块各一个 + 2 个公共）
│   ├── neu_common.h      # 状态码、容量常量、版本号
│   ├── file_system.h     # FileEntry（链表节点 + 安全字段）+ fs_* 接口
│   ├── security.h        # 用户表 / login / protect / security_check
│   ├── process.h         # PCB 与 process_* 接口
│   └── neuboot.h         # neuboot_init(folder) / neuboot_run
├── src/
│   ├── main.c            # CLI 主循环、命令分发（全组共用）
│   ├── common.c          # 状态码 → 文本
│   ├── file_system.c     # 64 KB Disk Image + 文件链表
│   ├── security.c        # 用户 / 权限 / 保护
│   ├── process.c         # fork + exec + 进程表
│   └── neuboot.c         # 五步引导 + 文件夹装载
├── disk/                 # NeuBoot 装载的文件夹（相当于"磁盘上的素材"）
│   ├── notes.txt         # 测试 view 的数据文件
│   ├── hello.c           # 源文件，同时用 view 演示
│   └── worker.c          # 演示 plist / stop 的长驻程序
└── tests/
    ├── test_neu.c        # 126 项模块测试（make test）
    ├── smoke_input.txt   # 冒烟输入（make smoke）
    └── cli_test.py       # 10 个端到端场景（python3 tests/cli_test.py）
```

> `disk/helloworld` 和 `disk/worker` 是 `make` 从同目录 `.c` 编出来的，
> 已 gitignore；提交只需要 `.c` / `.h`。

---

## 5. 四个模块

| 模块 | 文件 | 要点 |
|---|---|---|
| 进程管理 | `src/process.c` | `fork` → `chmod` → `execl`；5 个槽位；`waitpid(WNOHANG)` 回收；退出时 `kill` 收尾 |
| 文件管理 | `src/file_system.c` | 64 KB Disk Image + 链表；删除后的空洞靠压实回收；副本继承保护设置 |
| 安全 | `src/security.c` | 用户表 + 当前用户；`security_check()` 是唯一授权入口 |
| NeuBoot | `src/neuboot.c` | 五步引导；扫文件夹、识别 ELF、打印启动信息 |

详细分工、每人要交什么、自测清单 → **[docs/MODULES.md](docs/MODULES.md)**
每个函数的契约（参数、返回码、所有权） → **[docs/INTERFACES.md](docs/INTERFACES.md)**

---

## 6. `run` 的完整链路

```text
$ run helloworld
      │
      ├─ main.c       解析出 run / helloworld，参数个数校验
      ├─ security     security_check("run", "helloworld")
      │                  ├─ 文件不存在？→ not found
      │                  ├─ 不是程序？  → invalid argument
      │                  ├─ 受保护且不在白名单？→ permission denied
      ├─ file_system  fs_read() 借出 Disk Image 里的程序字节（不复制）
      ├─ process      process_create()
      │                  ├─ 写 /tmp/neu_run_1
      │                  ├─ chmod 0700
      │                  ├─ fflush(stdout)
      │                  ├─ fork()
      │                  ├─ 子进程：execl("/tmp/neu_run_1", "helloworld", NULL)
      │                  └─ 父进程：登记 ID 1 + Linux PID，等约 100ms 收割秒退程序
      └─ neuboot      打印 [BOOT] Loaded 'helloworld' as PID 1.
```

真实输出：

```text
$ run helloworld
Hello World
[BOOT] Loaded 'helloworld' as PID 1.

$ run worker
worker started (pid 185)
[BOOT] Loaded 'worker' as PID 1.

$ plist
ID   NAME                 STATE     LINUX PID
1    worker               running   185

$ stop 1
$ plist
ID   NAME                 STATE     LINUX PID
No processes running.
```

---

## 7. 测试

```bash
make test                    # 126 项模块检查 → TEST RESULT: PASS
make smoke                   # 十条命令跑一遍，眼看输出
make check                   # test + smoke
python3 tests/cli_test.py    # 10 个端到端场景 → CLI RESULT: PASS
```

- `tests/test_neu.c`：直接调模块函数，验证接口合同（装载、链表、权限矩阵、5 个上限）。
- `tests/cli_test.py`：真启动 `./neuromini`，断言用户看到的文字（含失败路径）。

两类测试都在**项目根目录**执行（NeuBoot 要读 `./disk`）。

---

## 8. 演示脚本（录视频照着做）

```text
# 1. 启动 —— 必须拍到
$ ./neuromini
（五步启动信息、装载的文件、Disk Image 大小）

# 2. 文件管理
list
view notes.txt
view hello.c
copy notes.txt backup.txt
list
rename backup.txt notes2.txt
list
delete notes2.txt
list

# 3. 进程管理
run helloworld        ← 打印 Hello World
run worker            ← 长驻
plist                 ← 看到 worker running
stop 1
plist                 ← 没了

# 4. 安全
protect notes.txt alice          ← 你是 guest → 被拒绝
login root root
protect notes.txt alice          ← 成功
login guest guest
view notes.txt                   ← 被拒绝
login alice 1234
view notes.txt                   ← 可以看
login root wrong                 ← 失败，但 alice 仍然登录着
view notes.txt                   ← 仍然可以看
login root root
unprotect notes.txt              ← 加分项
login guest guest
view notes.txt                   ← 又能看了

# 5. 失败路径
run
run no-such-file
run notes.txt
stop abc
unknown
exit
```

> S17 最后一句："A feature that is not shown cannot get its extra marks."
> **加分项必须在视频里拍到**：五步启动信息 + `unprotect`。

---

## 9. 加分项现状（2 / 5）

| 加分项 | 状态 |
|---|---|
| 启动信息（装载文件 + Disk Image 大小 + 步骤） | ✅ 已做 |
| `unprotect` 命令 | ✅ 已做 |
| 命令历史（↑ 翻上一条） | ❌ 未做 |
| 进程用链表代替数组 | ❌ 未做（目前按 S7 基线用数组） |
| 目录层级 + `cd` / `mkdir` | ❌ 未做（工作量大） |

---

## 10. 提交前检查

- [ ] `make clean && make` → 0 error / **0 warning**
- [ ] `make test` → `126 项检查，0 个失败。TEST RESULT: PASS`
- [ ] `make smoke` → 没有崩溃
- [ ] `python3 tests/cli_test.py` → 10/10
- [ ] 演示视频录好（`.mp4`，≤15 分钟，**四人出镜**，包含启动 + 十条命令 + 两个加分项）
- [ ] 打包 zip：**全部 `.c` / `.h`** + `演示.mp4`
      提交包**不要**带 `src/*.o`、`src/*.d`、`neuromini`、`disk/helloworld`、`disk/worker`
- [ ] 截止前 30 分钟上传（不接受迟交）

---

## 11. 已知限制

1. **只能跑在 Linux/WSL**：Windows 原生没有 `fork`。
2. **没有持久化**：断电即丢，每次启动都从 `disk/` 重新装载（作业也不要求）。
3. **密码是明文**：教学示例；正确的做法是加盐哈希。
4. **白名单上限 8 个用户/文件**（`NEU_MAX_ACL`）。
5. **`run` 会在 `/tmp` 留下一个临时文件**，进程结束或退出时删除；
   异常断电可能残留，`make clean` 会清 `/tmp/neu_run_*`。
