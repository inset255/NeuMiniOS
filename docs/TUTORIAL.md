# NeuMiniOS 从零开始教程

> **适用对象**：第一次拿到这个项目的人，或者第一次在 Windows 上装 Linux 编译环境的人。
> **目标**：从一台什么都没装的电脑，做到能在终端里敲 `list`、`run demo.bin`、`plist`，
> 并且知道怎么改代码、怎么验证没改坏。
> **预计耗时**：约 40 分钟（其中 10 分钟左右是装完重启的等待）。
>
> 这套步骤已经在真实机器上跑通：**Windows 11 (10.0.26300) + WSL2 Ubuntu +
> GCC 15.2.0 + GNU Make 4.4.1**。

**其他文档的分工：**

| 想知道什么 | 看哪份 |
|---|---|
| 跟着一步步装环境（本文） | `docs/TUTORIAL.md` |
| 命令速查 / 三条路线的对比 / 排错表 | [SETUP.md](SETUP.md) |
| 四个子系统怎么设计的、答辩怎么讲 | [WALKTHROUGH.md](WALKTHROUGH.md) |
| 接口合同（状态码 / 所有权 / 权限 / 镜像格式） | [INTERFACES.md](INTERFACES.md) |
| 这个项目当前状态和遗留项 | [../HANDOFF.md](../HANDOFF.md) |

---

## 目录

1. [先看你最后会得到什么](#1-先看你最后会得到什么)
2. [准备工作](#2-准备工作)
3. [第 1 步：安装 WSL2 + Ubuntu](#3-第-1-步安装-wsl2--ubuntu)
4. [第 2 步：安装 C 编译器和 make](#4-第-2-步安装-c-编译器和-make)
5. [第 3 步：找到项目目录](#5-第-3-步找到项目目录)
6. [第 4 步：第一次编译](#6-第-4-步第一次编译)
7. [第 5 步：第一次运行](#7-第-5-步第一次运行)
8. [第 6 步：跑测试，确认环境没问题](#8-第-6-步跑测试确认环境没问题)
9. [第 7 步：把 8 个命令玩一遍](#9-第-7-步把-8-个命令玩一遍)
10. [第 8 步：故意让它失败（答辩重点）](#10-第-8-步故意让它失败答辩重点)
11. [第 9 步：权限演示](#11-第-9-步权限演示)
12. [第 10 步：改代码的工作流](#12-第-10-步改代码的工作流)
13. [第 11 步：提交前自检](#13-第-11-步提交前自检)
14. [附录 A：没有 WSL 怎么办](#附录-a没有-wsl-怎么办windows-原生方案)
15. [附录 B：项目文件导览](#附录-b项目文件导览)
16. [附录 C：一页纸速查](#附录-c一页纸速查)
17. [附录 D：错误速查表](#附录-d错误速查表)

---

## 1. 先看你最后会得到什么

做完这个教程，你会看到这样的东西：

```text
NeuMiniOS 0.2.0
Type 'help' for commands.
[SEC] Session user: student
[BOOT] NeuMiniOS boot loader ready (image format v1, 24-byte header).
neu> run demo.bin
[BOOT] Image 'demo.bin' accepted: 126 bytes, entry 0x00001000, 102 byte payload, checksum 0x21c4b055.
[BOOT] Loaded 'demo.bin' as PID 1.
neu> plist
Processes: 1/16
  PID  STATE        SIZE  NAME
    1  ready         126  demo.bin
neu> delete sys.bin
Error: delete failed: permission denied.
neu> exit
[BOOT] Shutdown.
```

以及这样的测试结果：

```text
152 checks, 0 failure(s).
TEST RESULT: PASS
```

---

## 2. 准备工作

| 需要什么 | 说明 | 怎么确认 |
|---|---|---|
| Windows 10 2004+ 或 Windows 11 | 旧版本装不了 WSL2 | `winver` |
| **管理员权限**（只要一次） | 装 WSL 用 | — |
| 磁盘空间约 **5 GB** | Ubuntu + 编译工具 | — |
| 网络 | `apt` 要下载约 400 MB | — |
| 约 40 分钟 | 含重启 | — |

**不需要**：

- ❌ Visual Studio / VS Code（VS Code 只是编辑器，装不装都行）
- ❌ CMake、`.sln` 项目文件
- ❌ 任何第三方 C 库

课程材料只要求：**C 语言 + GCC + 能跑的命令行程序**。

---

## 3. 第 1 步：安装 WSL2 + Ubuntu

### 3.1 用管理员身份打开 PowerShell

开始菜单 → 输入 `PowerShell` → 右键 → **以管理员身份运行**。
窗口标题应该带"管理员"。

> ⚠️ 这一步必须用管理员，否则会报"拒绝访问"。

### 3.2 执行安装命令

```powershell
wsl --install -d Ubuntu
```

它会自动做三件事：启用 WSL 功能、装 WSL2 内核、下载 Ubuntu。

### 3.3 重启电脑

命令执行完会提示重启。**保存好手头的东西，然后重启。**

### 3.4 首次启动 Ubuntu，设置账号

重启后，Ubuntu 会**自动弹出一个终端窗口**（没弹就从开始菜单搜 "Ubuntu" 打开）。

它会让你做三件事：

```text
Enter new UNIX username:        ← 输入一个英文小写用户名，比如 dev
New password:                    ← 输入密码
Retype new password:             ← 再输一遍
```

> ⚠️ **输入密码时屏幕上什么都不显示**（连星号都没有），这是 Linux 的正常行为，
> 不是卡住了。盲打完按回车即可。

### 3.5 验证

回到 **Windows PowerShell**（不是 Ubuntu 窗口），执行：

```powershell
wsl -l -v
```

✅ **检查点**：应该看到类似

```text
  NAME            STATE           VERSION
* Ubuntu          Running         2
```

`STATE` 是 `Running` 或 `Stopped` 都行，**关键是 `VERSION` 必须是 `2`**。

❌ 如果 `VERSION` 是 1：

```powershell
wsl --set-version Ubuntu 2
```

❌ 如果这一步失败，见 [附录 D](#附录-d错误速查表)。

---

## 4. 第 2 步：安装 C 编译器和 make

### 4.1 进入 Ubuntu

在 **Windows PowerShell** 里执行：

```powershell
wsl
```

提示符会从 `PS D:\...>` 变成类似：

```text
dev@DESKTOP-XXXX:~$
```

> **现在开始，命令都是在 Ubuntu 里敲的**，不要和 PowerShell 混。
> 判断方法：提示符前面没有 `PS`。

### 4.2 安装编译工具

```bash
sudo apt update
sudo apt install -y build-essential
```

`sudo` 会问你密码——**就是 3.4 步设的那个 Linux 密码**（不是 Windows 登录密码）。

第一次执行会下载几百 MB，耐心等。中间如果出现 `Do you want to continue? [Y/n]`，
直接回车（默认 Yes）。

### 4.3 验证

```bash
gcc --version
make --version
```

✅ **检查点**：应该看到

```text
gcc (Ubuntu 15.2.0-16ubuntu1) 15.2.0
...
GNU Make 4.4.1
```

版本号可能略有不同（13.x、14.x 都可以），**只要不是 "command not found" 就行**。

---

## 5. 第 3 步：找到项目目录

### 5.1 关键概念：WSL 怎么访问 Windows 的 D 盘

Windows 的 `D:\` 在 Ubuntu 里是 `/mnt/d/`，所以：

```text
Windows 路径：D:\operation system\NeuMiniOS
Ubuntu 路径： /mnt/d/operation system/NeuMiniOS
```

### 5.2 进入项目

```bash
cd "/mnt/d/operation system/NeuMiniOS"
```

> ⚠️ **路径里有空格，双引号不能省**。省了会报 `No such file or directory`。

**你的路径可能不一样**（文件夹放在别处 / 别人发给你的）。判断方法：

```bash
cd "/mnt/d/"       # 先到这里看看有什么
ls                 # 列出 D 盘内容
```

### 5.3 确认找对了地方

```bash
ls
```

✅ **检查点**：应该看到

```text
Makefile  README.md  build.ps1  docs  include  run.ps1  src  tests
```

如果看到的是别的东西，说明路径不对，回到 5.2。

---

## 6. 第 4 步：第一次编译

```bash
make clean && make
```

✅ **检查点**：应该看到 8 条 `gcc` 命令，并且**没有任何 warning**：

```text
gcc -Iinclude -std=c11 -Wall -Wextra -Wpedantic -O2 -g -MMD -MP -c src/common.c -o src/common.o
gcc -Iinclude -std=c11 -Wall -Wextra -Wpedantic -O2 -g -MMD -MP -c src/file_system.c -o src/file_system.o
gcc -Iinclude -std=c11 -Wall -Wextra -Wpedantic -O2 -g -MMD -MP -c src/main.c -o src/main.o
gcc -Iinclude -std=c11 -Wall -Wextra -Wpedantic -O2 -g -MMD -MP -c src/neu_image.c -o src/neu_image.o
gcc -Iinclude -std=c11 -Wall -Wextra -Wpedantic -O2 -g -MMD -MP -c src/neuboot.c -o src/neuboot.o
gcc -Iinclude -std=c11 -Wall -Wextra -Wpedantic -O2 -g -MMD -MP -c src/process.c -o src/process.o
gcc -Iinclude -std=c11 -Wall -Wextra -Wpedantic -O2 -g -MMD -MP -c src/security.c -o src/security.o
gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -g  src/*.o -o neuromini
```

前 7 条是编译每个 `.c`，最后 1 条是把它们链接成 `neuromini`。

**关于 warning**：`-Wall -Wextra -Wpedantic` 是"很严格的警告"。
这个项目在 GCC 15.2.0 下是**零警告**的。如果你看到 `warning:`，说明代码被改动过，
或者编译器版本差异——把警告贴出来。

❌ 报 `make: command not found` → 第 2 步没做完，`sudo apt install -y build-essential`
❌ 报 `No rule to make target` → 你不在项目目录里，`cd` 回去
❌ 报 `missing separator` → Makefile 被改成空格缩进了（必须用 TAB）

---

## 7. 第 5 步：第一次运行

```bash
./neuromini
```

✅ **检查点**：应该看到

```text
NeuMiniOS 0.2.0
Type 'help' for commands.
[SEC] Session user: student
[BOOT] NeuMiniOS boot loader ready (image format v1, 24-byte header).
neu>
```

最后那个 `neu>` 是**提示符**，光标停在那里等你输入。

### 试三条命令

```text
neu> help
```

```text
NeuMiniOS commands:
  list                         List files
  view <file>                  Show file contents
  delete <file>                Delete a file
  copy <file> <new file>       Copy a file
  rename <file> <new name>     Rename a file
  run <file>                   Load and start a program image
  plist                        List processes
  stop <pid>                   Stop a process
  help                         Show this help
  exit                         Leave NeuMiniOS
```

```text
neu> list
```

```text
Files: 7/10 in use
  NAME                         SIZE
  notes.txt                     343
  todo.txt                      247
  sys.bin                        94
  empty.bin                       0
  bad.bin                        47
  demo.bin                      126
  trunc.bin                      40
```

```text
neu> exit
```

```text
[BOOT] Shutdown.
```

回到 Linux 提示符。

> **退出方式**：`exit`，或者按 `Ctrl + Z` 再回车（发送 EOF）。

---

## 8. 第 6 步：跑测试，确认环境没问题

这一步很重要——它能证明你的编译环境是对的，而不是"碰巧能跑"。

### 8.1 模块级测试（152 项）

```bash
make test
```

✅ **检查点**：最后两行必须是

```text
152 checks, 0 failure(s).
TEST RESULT: PASS
```

（前面会有很多打印，那是各模块正常工作时的输出，属于正常现象。）

### 8.2 端到端 CLI 测试（12 个场景）

需要 Python 3（Ubuntu 一般自带）：

```bash
python3 tests/cli_test.py
```

✅ **检查点**：

```text
12/12 CLI cases passed.
CLI RESULT: PASS
```

❌ 如果提示 `python3: command not found`：
`sudo apt install -y python3`

### 8.3 冒烟测试（可选）

```bash
make smoke
```

它会用 `tests/smoke_input.txt` 里的输入跑一遍，输出很长，肉眼看一眼有没有崩溃即可。

---

## 9. 第 7 步：把 8 个命令玩一遍

重新启动程序：

```bash
./neuromini
```

按顺序敲下面的命令，每条都对照看输出。

### `list` — 看文件表

```text
neu> list
Files: 7/10 in use
...（7 个文件和大小）
```

`7/10` 表示 10 个槽位用了 7 个。

### `view <file>` — 看文件内容

文本文件原样输出：

```text
neu> view notes.txt
--- notes.txt (343 bytes) ---
NeuMiniOS notes
---------------
Every command travels through the same chain:
...
```

二进制文件自动打印十六进制：

```text
neu> view demo.bin
--- demo.bin (126 bytes, binary) ---
  00000000  4e 45 55 42 01 00 18 00  00 10 00 00 66 00 00 00 |NEUB........f...|
  00000010  55 b0 c4 21 00 00 00 00  4e 45 55 4d 49 4e 49 2d |U..!....NEUMINI-|
  ...
```

空文件：

```text
neu> view empty.bin
--- empty.bin (0 bytes) ---
(empty file)
```

### `copy <源> <新文件>` — 复制

```text
neu> copy notes.txt notes-copy.txt
Copied 'notes.txt' to 'notes-copy.txt'.
```

再 `list` 会看到 8/10。

### `rename <旧名> <新名>` — 改名

```text
neu> rename notes-copy.txt backup.txt
Renamed 'notes-copy.txt' to 'backup.txt'.
```

### `delete <file>` — 删除

```text
neu> delete backup.txt
Deleted 'backup.txt'.
```

### `run <file>` — 加载镜像（NeuBoot，核心命令）

```text
neu> run demo.bin
[BOOT] Image 'demo.bin' accepted: 126 bytes, entry 0x00001000, 102 byte payload, checksum 0x21c4b055.
[BOOT] Loaded 'demo.bin' as PID 1.
```

两行分别代表：**校验通过**（大小、入口地址、payload、校验和），**进程创建成功**。

### `plist` — 看进程表

```text
neu> plist
Processes: 1/16
  PID  STATE        SIZE  NAME
    1  ready         126  demo.bin
```

### `stop <pid>` — 停止进程

```text
neu> stop 1
PID 1 ('demo.bin') stopped.
```

再 `plist`，状态变成 `stopped`。

---

## 10. 第 8 步：故意让它失败（答辩重点）

**老师最喜欢问的是"出错怎么办"**。这 7 条失败路径全部是设计好的，逐个跑一遍：

| 命令 | 你要看到的输出 | 说明 |
|---|---|---|
| `run` | `Usage: run <file>` | 少了参数 |
| `run missing.bin` | `[BOOT] Image 'missing.bin' was not found.` | 文件不存在 |
| `run empty.bin` | `[BOOT] Rejected 'empty.bin': image is empty.` | 空文件 |
| `run bad.bin` | `[BOOT] Rejected 'bad.bin': bad magic (not a NeuMiniOS image).` | 不是镜像 |
| `run trunc.bin` | `[BOOT] Rejected 'trunc.bin': payload size does not match...` | 文件被截断 |
| `stop abc` | `Error: PID must be a positive integer.` | 参数非法 |
| `stop 99` | `Error: stop failed: not found.` | 进程不存在 |
| `unknown` | `Error: No such command 'unknown'.` | 未知命令 |
| `delete sys.bin` | `Error: delete failed: permission denied.` | 权限不足 |

> 注意：`run` 失败时通常是**两行**——
> 第一行 `[BOOT] Rejected ...` 是具体原因（给人看），
> 第二行 `Error: run failed: invalid argument.` 是统一状态（给程序看）。

---

## 11. 第 9 步：权限演示

项目有三种角色：`student`（默认）、`guest`（只读）、`admin`（管理员）。

### 只读用户

```bash
NEUMINIOS_USER=guest ./neuromini
```

```text
neu> list
Files: 7/10 in use          ← 能看
neu> delete notes.txt
Error: delete failed: permission denied.   ← 不能改
neu> run demo.bin
Error: run failed: permission denied.      ← 不能运行
neu> stop 1
Error: stop failed: permission denied.
```

### 管理员

```bash
NEUMINIOS_USER=admin ./neuromini
```

```text
neu> delete sys.bin
Deleted 'sys.bin'.           ← 管理员能删受保护文件
```

### 恢复默认

正常用 `./neuromini` 就是 `student`。

---

## 12. 第 10 步：改代码的工作流

### 12.1 改一个 `.c` 文件

比如把提示符改了，或者改某个函数的逻辑。改完：

```bash
make
```

✅ 只会重新编译你改动的那个文件（其它 `.o` 还在），很快。

### 12.2 改头文件

```bash
make
```

会**重新编译所有依赖它的文件**——这是 `-MMD -MP` 的功劳（它把每个 `.c` 依赖哪些
`.h` 记录在 `src/*.d` 里）。

如果你改了头文件却没触发重编，说明 `.d` 文件丢了，`make clean && make` 一次。

### 12.3 彻底重来

```bash
make clean && make
```

### 12.4 每次改完必须做的事

```bash
make && make test
```

✅ **检查点**：仍然是 `0 warning` + `TEST RESULT: PASS`。

**返回值测试是有回归保护的**：你改 A 模块，B 模块的测试会告诉你有没有改坏。

### 12.5 想开内存检查

```bash
gcc -g -std=c11 -Wall -Wextra -Wpedantic -fsanitize=address,undefined \
    -Iinclude tests/test_neu.c src/common.c src/file_system.c src/neu_image.c \
    src/process.c src/security.c src/neuboot.c -o /tmp/test_asan
/tmp/test_asan
```

✅ 应该跑完 152 项且**没有任何 AddressSanitizer 报告**。

（注意：要手写源文件列表，不能 `src/*.c`——那会把带 `main()` 的 `main.c` 也编进来。）

---

## 13. 第 11 步：提交前自检

```text
[ ] make clean && make       → 0 error, 0 warning
[ ] make test                → 152 checks, 0 failure(s). TEST RESULT: PASS
[ ] make smoke               → 没有崩溃
[ ] python3 tests/cli_test.py → 12/12
[ ] ./neuromini 手动跑一遍本文第 9、10、11 步
[ ] 没有改动别人的 .c 文件和 include/*.h
[ ] 如果新增了 .c 文件，确认 make 能自动收集（它会，用通配符）
```

---

## 附录 A：没有 WSL 怎么办（Windows 原生方案）

如果你不想装 WSL，可以在 Windows 上装 MSYS2 的 GCC：

1. 下载安装 MSYS2：<https://www.msys2.org/>（默认装到 `C:\msys64`）
2. 打开开始菜单里的 **MSYS2 UCRT64**（注意不是 "MSYS2 MSYS"）
3. 执行：

```bash
pacman -Syu
pacman -S --needed mingw-w64-ucrt-x86_64-gcc make
```

4. 把这两个目录加进**系统 PATH**（Win+R → `sysdm.cpl` → 高级 → 环境变量）：
   `C:\msys64\ucrt64\bin` 和 `C:\msys64\usr\bin`
5. **重开 PowerShell**，然后：

```powershell
gcc --version
cd "D:\operation system\NeuMiniOS"
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
.\neuromini.exe
```

也可以直接 `make`（Makefile 在 Windows 下会自动给产物加 `.exe` 后缀）。

> 注意：项目里的 `build.ps1` **需要真正的 gcc 在 PATH 里**。
> 如果没装 MSYS2，它会提示 `gcc was not found in PATH`——这是正常的。

---

## 附录 B：项目文件导览

```text
NeuMiniOS/
├── Makefile              构建脚本：all / test / smoke / check / run / clean
├── build.ps1             Windows 编译（调 gcc）
├── run.ps1               Windows 运行
├── README.md             项目说明 + 演示脚本
├── HANDOFF.md            交接文档 + 验证证据
├── docs/
│   ├── TUTORIAL.md        ← 你正在看的这份
│   ├── SETUP.md          环境搭建速查 + 排错
│   ├── WALKTHROUGH.md    四个子系统讲解 + 答辩问答
│   └── INTERFACES.md     接口合同
├── include/              6 个头文件（接口都在这里，签名不要改）
│   ├── neu_common.h      状态码、容量常量、版本号
│   ├── file_system.h     文件管理接口
│   ├── security.h        安全接口
│   ├── process.h         进程管理接口
│   ├── neuboot.h         NeuBoot 接口
│   └── neu_image.h       镜像格式（magic/version/entry/size/checksum）
├── src/                  7 个源文件
│   ├── main.c            CLI 主循环、命令解析、分发
│   ├── common.c          状态码 → 文字
│   ├── file_system.c     内存文件表
│   ├── security.c        用户 / 权限 / 受保护资源
│   ├── process.c         PCB 链表、PID、状态
│   ├── neuboot.c         装载、校验、交接
│   └── neu_image.c       镜像编解码与校验
└── tests/
    ├── test_neu.c        152 项模块测试
    ├── smoke_input.txt   冒烟输入
    └── cli_test.py       12 个端到端场景
```

> **重要**：7 个演示文件（`notes.txt`、`demo.bin` 等）**不是磁盘上的文件**，
> 是程序启动时在内存里生成的。所以换目录、换机器都不影响，也不会"文件丢了"。

---

## 附录 C：一页纸速查

### 环境已装好时

```bash
wsl                                    # 从 PowerShell 进 Ubuntu
cd "/mnt/d/operation system/NeuMiniOS" # 进项目
make clean && make                     # 编译
make test                              # 测试（应 152 checks PASS）
./neuromini                            # 运行
```

### 常用命令

```bash
make              # 增量编译
make clean        # 删掉所有产物
make test         # 模块测试
make smoke        # 冒烟输入
make check        # test + smoke
make run          # 编译并运行
```

### 演示时最常打的

```text
list
run demo.bin
plist
stop 1
run bad.bin        ← 失败演示
delete sys.bin     ← 权限演示
exit
```

### 权限切换

```bash
NEUMINIOS_USER=guest ./neuromini
NEUMINIOS_USER=admin ./neuromini
```

```powershell
$env:NEUMINIOS_USER = "guest"; .\neuromini.exe
Remove-Item Env:\NEUMINIOS_USER
```

### 判断你在哪

| 提示符 | 你在 |
|---|---|
| `PS D:\...>` | Windows PowerShell |
| `dev@xxx:~$` 或 `dev@xxx:/mnt/d/...#` | WSL / Ubuntu |

---

## 附录 D：错误速查表

| 报错 | 原因 | 解决 |
|---|---|---|
| `wsl --install` 报"拒绝访问" | 不是管理员 | 用**管理员** PowerShell |
| `wsl -l -v` 没有 Ubuntu | 没装发行版 | `wsl --install -d Ubuntu` |
| `wsl -l -v` 里 VERSION 是 1 | 还是 WSL1 | `wsl --set-version Ubuntu 2` |
| `cd /mnt/d/...` 报 `No such file` | 路径有空格没加引号 | `cd "/mnt/d/operation system/NeuMiniOS"` |
| `make: command not found` | 没装编译工具 | `sudo apt install -y build-essential` |
| `gcc: command not found` | 同上 | 同上 |
| `No rule to make target 'src/main.o'` | 不在项目目录 | `cd` 到有 `Makefile` 的目录 |
| `make` 报 `missing separator` | Makefile 被改成空格 | recipe 行必须以 **TAB** 开头 |
| `./neuromini: No such file` | 还没编译 | 先 `make` |
| `./neuromini: Permission denied` | 文件没有执行权限 | `chmod +x neuromini` |
| 一堆 `warning:` | 代码被改过 | 先 `git diff` / 对比原版；或贴出来问 |
| `TEST RESULT: FAIL` | 有测试没过 | 看上面的 `FAIL line N`，定位到文件和行号 |
| 在 PowerShell 里敲 `make` 报找不到 | PowerShell 没有 make | 先 `wsl` 进去，或在 WSL 里执行 |
| 在 Ubuntu 里敲 `.\neuromini.exe` 报错 | 那是 Windows 写法 | Linux 用 `./neuromini` |
| 在 PowerShell 里敲 `/mnt/d/...` 报错 | 那是 Linux 路径 | Windows 用 `D:\...` |

---

## 最后的建议

1. **先跑通再改代码**：把本文第 4～8 步走完，确认 `152 checks PASS`，再动 `.c` 文件。
2. **每次改完都跑 `make test`**：这是你的安全网。
3. **答辩前把第 9、10、11 步各练一遍**：正常路径谁都会，失败路径才是加分项。
4. **镜像格式是自定的**：老师如果给了正式格式，只需要改 `include/neu_image.h`
   和 `src/neu_image.c` 两个文件，其它模块不用动。答辩时要主动说明这一点。
