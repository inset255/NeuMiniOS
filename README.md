# NeuMiniOS

[![build](https://github.com/inset255/NeuMiniOS/actions/workflows/build.yml/badge.svg)](https://github.com/inset255/NeuMiniOS/actions/workflows/build.yml)

NeuMiniOS 是一个教学用的迷你操作系统前端：一个带 `neu>` 提示符的命令行，
把 8 个必需命令分发给四个子系统（文件管理、安全、NeuBoot 引导、进程管理）。

**当前版本 0.2.0：四个子系统都已实现并可运行。** 骨架阶段的 `not implemented`
占位已经全部替换，`make`、`make test`、`make check` 都能通过。

## 1. 已经实现的东西

| 命令 | 参数 | 分发目标 | 现在的行为 |
|---|---|---|---|
| `list` | 无 | `fs_list()` | 打印文件表（名称、大小、占用槽位） |
| `view <file>` | 1 个 | `fs_view()` | 文本原样输出；二进制打印十六进制 + ASCII |
| `delete <file>` | 1 个 | `fs_delete()` | 释放文件缓冲区并清空槽位 |
| `copy <file> <new file>` | 2 个 | `fs_copy()` | 深拷贝内容到新文件 |
| `rename <file> <new name>` | 2 个 | `fs_rename()` | 改名，冲突检查 |
| `run <file>` | 1 个 | `neuboot_run()` | 权限 → 读文件 → 校验镜像头 → 创建进程 → 输出 PID |
| `plist` | 无 | `process_list()` | 打印 PID / 状态 / 镜像大小 / 名字 |
| `stop <pid>` | 1 个 | `process_stop()` | 把进程置为 `stopped` |
| `help` | 无 | CLI | 打印命令帮助 |
| `exit` / `quit` | 无 | CLI | 退出 |

CLI 骨架本身也补了两个已知缺口：

- 超过 127 字符的输入行会被整行丢弃并报 `Error: input line is too long.`，
  不会再被当成两条命令执行。
- 子系统初始化失败时会按相反顺序逐级清理，不会留下半初始化的状态。

## 2. 依据的资料

| 资料 | 对应实现 |
|---|---|
| NeuMiniOS CLI Tutorial (1).docx | `fgets()` 读整行、去 `\r\n`、`strtok()` 拆分、`strcmp()` 分发、未知命令提示 |
| NeuMiniOS CLI Lecture (2).pptx | `neu>` 提示符、六步 CLI 流程、8 个必需命令、错误处理 |
| NeuMiniOS File Management Tutorial #1.docx | 内存文件表、`malloc`/`free` 管理文件数据 |
| Pointers & Dynamic Memory Allocation Tutorial (1).pdf | 借用指针 vs 拥有指针、深拷贝、失败路径释放 |
| Linked Lists & Trees Tutorial (2).pdf | 进程 PCB 单链表 |

资料缺口（**答辩要主动说明**）：课程材料没有给 NeuBoot 的镜像格式。本项目自定了一套
24 字节头部（magic/version/header size/entry/payload size/checksum/flags），
全部集中在 `include/neu_image.h` 与 `src/neu_image.c`。老师给出正式格式后只改这两个文件。

### 2.1 课程要求对照

通读五份材料后的结论：材料只要求 **C 语言 + GCC + 可运行的命令行程序**，
**没有**要求 IDE、Visual Studio、`.sln`、CMake、在线平台或特定目录结构。
starter 包里的 `README.txt` 给的示例命令是 `gcc -Wall -Wextra part1.c -o part1`。

| 材料要求 | 本项目的做法 | 状态 |
|---|---|---|
| 用 C 语言 | 纯 C11，零第三方依赖 | ✅ |
| 用 GCC 编译 | `make`（`CC := gcc`），或单条<br>`gcc -std=c11 -Wall -Wextra -Wpedantic -Iinclude src/*.c -o neuromini` | ✅ 已在 GCC 15.2.0 上验证 |
| 能运行命令行程序 | `neu>` 交互式 CLI，8 个命令全部可用 | ✅ |
| 不强制 IDE / CMake / VS | 仓库里没有 `.sln` / `CMakeLists.txt`，VSCode 只是编辑器 | ✅ |

**GCC 验证记录（2026-12-06）**：在 **WSL2 Ubuntu + GCC 15.2.0 + GNU Make 4.4.1** 上执行

```bash
make clean && make && make test && make smoke
```

结果为 **0 warning、`152 checks, 0 failure(s). TEST RESULT: PASS`**；
另外用 `gcc -fsanitize=address,undefined` 跑了一遍测试，无任何内存/未定义行为报告。
完整证据见 [HANDOFF.md](HANDOFF.md) 第 3 节。

如果老师之后补发 starter zip / 项目模板 / 评分表，**以老师发的模板为准**。

## 3. 目录结构

```text
NeuMiniOS/
├── .github/workflows/
│   └── build.yml         # CI：每次 push 自动编译 + 跑三层测试
├── Makefile              # all / test / smoke / check / run / clean
├── build.ps1             # Windows 原生 gcc 编译
├── run.ps1               # Windows 运行
├── README.md
├── HANDOFF.md            # 交接文档（当前状态、下一步、答辩要点）
├── docs/
│   ├── TUTORIAL.md       # 从零开始教程（装 WSL → 编译 → 运行 → 演示，一页页跟做）
│   ├── SETUP.md          # 环境搭建与启动（WSL / Windows / 本机三条路线 + 排错）
│   ├── WALKTHROUGH.md    # 四个子系统讲解 + 答辩问答 + 建议的实验
│   ├── INTERFACES.md     # 接口合同：状态码、所有权、权限模型、镜像格式
│   └── GIT_WORKFLOW.md   # 版本管理与协作规范（分支、提交信息、回退、CI）
├── include/
│   ├── neu_common.h      # 状态码、容量常量、版本号
│   ├── file_system.h     # 文件管理接口
│   ├── security.h        # 安全接口
│   ├── process.h         # 进程管理接口
│   ├── neuboot.h         # NeuBoot 接口
│   └── neu_image.h       # 镜像格式与校验（新增）
├── src/
│   ├── main.c            # CLI 主循环、解析、分发、参数校验
│   ├── common.c          # 状态码 → 文本
│   ├── file_system.c     # 内存文件表
│   ├── security.c        # 用户/权限/受保护资源
│   ├── process.c         # PCB 链表、PID、状态
│   ├── neuboot.c         # 装载、校验、交接
│   └── neu_image.c       # 镜像格式编解码与校验
└── tests/
    ├── test_neu.c        # 模块级自动测试（make test）
    ├── smoke_input.txt   # 冒烟输入（make smoke）
    └── cli_test.py       # 端到端 CLI 测试（可选，纯标准库）
```

## 4. 编译和运行

> 完整的环境搭建、常见报错排查、从零到答辩的流程，见 [docs/SETUP.md](docs/SETUP.md)。
>
> 怎么用 Git 管版本、分支与提交规范、撤销回退、CI 说明，见 [docs/GIT_WORKFLOW.md](docs/GIT_WORKFLOW.md)。

### Linux / WSL

```bash
cd "/mnt/d/operation system/NeuMiniOS"
make
./neuromini
```

### Windows 原生 gcc

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
.\run.ps1
```

### 单条命令编译（不想用 make 时）

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic -Iinclude src/*.c -o neuromini
```

## 5. 启动后会看到什么（真实输出）

```text
NeuMiniOS 0.2.0
Type 'help' for commands.
[SEC] Session user: student
[BOOT] NeuMiniOS boot loader ready (image format v1, 24-byte header).
neu> list
Files: 7/10 in use
  NAME                         SIZE
  notes.txt                     343
  todo.txt                      247
  sys.bin                        94
  empty.bin                       0
  bad.bin                        47
  demo.bin                      126
  trunc.bin                      40
neu> run demo.bin
[BOOT] Image 'demo.bin' accepted: 126 bytes, entry 0x00001000, 102 byte payload, checksum 0x21c4b055.
[BOOT] Loaded 'demo.bin' as PID 1.
neu> plist
Processes: 1/16
  PID  STATE        SIZE  NAME
    1  ready         126  demo.bin
neu> stop 1
PID 1 ('demo.bin') stopped.
neu> view demo.bin
--- demo.bin (126 bytes, binary) ---
  00000000  4e 45 55 42 01 00 18 00  00 10 00 00 66 00 00 00 |NEUB........f...|
  00000010  55 b0 c4 21 00 00 00 00  4e 45 55 4d 49 4e 49 2d |U..!....NEUMINI-|
  ...
neu> run bad.bin
[BOOT] Rejected 'bad.bin': bad magic (not a NeuMiniOS image).
Error: run failed: invalid argument.
neu> delete sys.bin
Error: delete failed: permission denied.
neu> exit
[BOOT] Shutdown.
```

`fs_init()` 会预置 7 个演示文件，正好覆盖正常路径和全部失败路径：

| 文件 | 用途 |
|---|---|
| `notes.txt` / `todo.txt` | 文本文件，演示 `view` / `copy` / `rename` / `delete` |
| `demo.bin` | 合法的 NeuMiniOS 镜像，`run` 能成功 |
| `empty.bin` | 空文件 → `run` 失败 |
| `bad.bin` | 不是镜像 → `run` 失败（magic 不对） |
| `trunc.bin` | 截断的镜像 → `run` 失败（长度与头部不符） |
| `sys.bin` | 受保护的系统文件 → `delete`/`rename` 权限拒绝 |

## 6. 四个子系统

| 子系统 | 文件 | 实现要点 |
|---|---|---|
| File Management | `src/file_system.c` | 10 个固定槽位；每个文件独立 `malloc`；超长文件名拒绝而不是截断；`fs_read()` 返回借用指针；删除后槽位可复用 |
| Security | `src/security.c` | 三个角色（guest/student/admin）、权限位、操作→权限表、受保护资源；`security_check()` 被各子系统在操作入口调用 |
| NeuBoot | `src/neuboot.c` + `neu_image.c` | 权限 → 读镜像 → 校验头部（magic/version/entry/size/checksum）→ 交给进程管理；失败打印具体原因 |
| Process Management | `src/process.c` | PCB 单链表，最多 16 个；PID 单调递增；进程**自己复制**镜像；`plist`/`stop`；退出统一释放 |

## 7. 关键接口约定（完整版见 docs/INTERFACES.md）

- `fs_read()` 返回**借用指针**，调用者不能 `free()`；文件系统修改或关闭后失效。
- `process_create()` 的 `image` 也是**借用指针**，进程模块要保留就自己复制一份。
- 所有模块返回 `NEU_OK` 或 `neu_common.h` 里的错误码，不自己拼接错误文本。
- 权限检查由**实际操作模块**调用 `security_check()` 完成，而不是只靠 CLI 判断。
- CLI 只做解析和分发，不直接访问文件表、进程链表。

## 8. `run <file>` 的完整数据流

```text
neu> run demo.bin
        |
        v
main.c 解析出 cmd="run", arg1="demo.bin"
        |
        v
neuboot_run("demo.bin")
        |
        +--> security_check("run", "demo.bin")      需要 exec 权限
        |
        +--> fs_read("demo.bin", &image, &size)     借用指针，不复制
        |
        +--> neu_image_validate(image, size, ...)    magic/version/entry/size/checksum
        |
        +--> process_create("demo.bin", image, size, &pid)
        |        - 分配 PCB
        |        - malloc + memcpy 镜像（进程拥有自己的一份）
        |        - pid = next_pid++
        |        - state = PROCESS_READY，追加到链表尾
        |
        v
[BOOT] Loaded 'demo.bin' as PID 1.
```

失败路径：没有文件名、文件不存在、文件为空、magic 不对、版本不对、长度不符、
checksum 不符、内存不足、进程表满、权限不足 —— 每条都返回具体状态码。

## 9. 测试

```bash
make test            # 模块级自动测试（返回码 + 数据正确性），返回 0 表示全过
make smoke           # 用 tests/smoke_input.txt 跑一遍 CLI，肉眼看输出
make check           # test + smoke
python3 tests/cli_test.py    # 可选：端到端断言用户看到的输出
```

`make test` 覆盖：镜像格式的 10 种非法情况、文件表的满/冲突/权限、文件名长度边界、
进程表的满/重复停止/不存在 PID、`run` 的全部失败路径、镜像深拷贝（删掉文件后进程仍在）、
guest/admin 会话的权限差异。当前共 **152 项检查，0 失败**；`tests/cli_test.py` 共
**12 个端到端场景**，全部通过。

## 10. 演示脚本（答辩用）

```text
help                     # 命令总览
list                     # 文件表
view notes.txt           # 读文本
run demo.bin             # 正常加载 → PID 1
plist                    # 进程表
stop 1                   # 停止 → 再 plist 看状态变化
run empty.bin            # 失败：空文件
run bad.bin              # 失败：magic 不对
run trunc.bin            # 失败：截断
run missing.bin          # 失败：文件不存在
delete sys.bin           # 失败：权限不足
copy notes.txt sys.bin   # 失败：权限不足
stop abc                 # 失败：PID 非法
unknown                  # 失败：未知命令
exit
```

权限演示：

```powershell
$env:NEUMINIOS_USER = "guest"; .\neuromini.exe   # 只读，delete/run/stop 全部被拒绝
$env:NEUMINIOS_USER = "admin"; .\neuromini.exe   # 可以删除 sys.bin
```

## 11. 已知限制

1. 镜像格式是自定的临时约定，等老师确认（见第 2 节）。
2. 每个文件只有一个缓冲区，`fs_read()` 的借用指针在文件系统修改后失效（已在文档中说明）。
3. 没有真正的磁盘持久化：文件表在内存里，退出即丢失。
4. 没有登录/认证：用户来自 `NEUMINIOS_USER` 环境变量，是演示用的简化。
5. 进程状态只用到 `READY` / `STOPPED`；没有调度器和 `RUNNING`/`TERMINATED` 的转换。
6. 输入行上限 127 字符（整行丢弃并提示）。
