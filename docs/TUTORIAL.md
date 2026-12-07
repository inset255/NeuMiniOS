# NeuMiniOS 从零开始教程

> **适用对象**：第一次拿到这个项目、或第一次在 Windows 上装 Linux 编译环境的人。
> **目标**：从一台什么都没装的电脑，做到能敲 `list`、`run helloworld`、`plist`，
> 并且知道怎么改代码、怎么确认没改坏。
> **预计耗时**：约 40 分钟（含一次重启）。

**其他文档分工**

| 想知道什么 | 看哪份 |
|---|---|
| 跟着一步步做（本文） | `docs/TUTORIAL.md` |
| 环境速查 / 排错表 | [SETUP.md](SETUP.md) |
| 四个人各负责什么、怎么自测 | [MODULES.md](MODULES.md) |
| 函数签名 / 返回码 / 所有权 | [INTERFACES.md](INTERFACES.md) |

---

## 1. 先看你最后会得到什么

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

$ run helloworld
Hello World
[BOOT] Loaded 'helloworld' as PID 1.

$ exit
[BOOT] shutdown.
```

---

## 2. 准备

| 需要 | 说明 |
|---|---|
| Windows 10 2004+ / Windows 11 | 旧版本装不了 WSL2 |
| 管理员权限（一次） | 装 WSL 用 |
| 磁盘 ~5 GB、网络 | Ubuntu + 编译工具 |
| 约 40 分钟 | 含重启 |

**不需要**：Visual Studio、CMake、`.sln`、任何第三方库。
作业只要求 **C 语言 + GCC + 能跑的命令行程序**，并且**必须跑在 Linux 上**
（`run` 用的是 `fork()`）。

---

## 3. 第 1 步：装 WSL2 + Ubuntu

管理员 PowerShell（开始菜单 → PowerShell → 右键 → 以管理员身份运行）：

```powershell
wsl --install -d Ubuntu
```

重启电脑 → 开始菜单搜 "Ubuntu" 打开 → 设置用户名和密码。

> ⚠️ **输密码时屏幕什么都不显示**（连星号都没有），这是 Linux 正常行为。

验证（回 Windows PowerShell）：

```powershell
wsl -l -v
```

✅ 看到 `VERSION` 是 **2** 就对了。

---

## 4. 第 2 步：装编译工具

```powershell
wsl
```

提示符变成 `你的用户名@机器名:~$`，**接下来都在 Ubuntu 里敲**。

```bash
sudo apt update
sudo apt install -y build-essential python3
gcc --version
make --version
```

✅ 期望看到 `gcc (Ubuntu ...) 1x.x` 和 `GNU Make 4.x`。

---

## 5. 第 3 步：进项目目录

```bash
cd "/mnt/d/operation system/NeuMiniOS"
ls
```

✅ 应该看到 `Makefile README.md disk docs include src tests`。

> 路径有空格，**双引号不能省**。
> `D:\` 在 WSL 里是 `/mnt/d/`。

> ⚠️ **先确认你在哪个环境**：提示符是 `PS D:\...>` 说明还在 Windows PowerShell，
> 敲 `/mnt/d/...`、`make`、`./neuromini` 都会报错。要先 `wsl` 进去
> （提示符变成 `你的用户名@机器名:~$`），或者直接在 PowerShell 里用 `.\run.ps1`。

---

## 6. 第 4 步：编译

```bash
make clean && make
```

✅ 期望看到 9 条 `gcc` 命令（6 个源文件 + 链接 + 2 个演示程序），**零 warning**：

```text
gcc -Iinclude -D_POSIX_C_SOURCE=200809L -std=c11 -Wall -Wextra -Wpedantic -O2 -g -MMD -MP -c src/main.c -o src/main.o
...
gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -g  src/*.o -o neuromini
gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -g disk/hello.c -o disk/helloworld
gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -g disk/worker.c -o disk/worker
```

> `-D_POSIX_C_SOURCE=200809L` 不能少：`-std=c11` 是严格 ANSI 模式，
> 不加这个宏，`fork` / `kill` / `opendir` 都会被 glibc 藏起来，编译报
> `implicit declaration of function 'kill'`。

---

## 7. 第 5 步：第一次运行

```bash
./neuromini
```

✅ 看到"第 1 节"那五步启动信息 + `$` 提示符。

试三条命令：

```text
$ list
NAME                         SIZE  TYPE
hello.c                       528  data
helloworld                  17360  program
notes.txt                     266  data
worker                      19512  program
worker.c                      858  data

$ view notes.txt
NeuMiniOS demo notes.
...

$ run helloworld
Hello World
[BOOT] Loaded 'helloworld' as PID 1.

$ exit
[BOOT] shutdown.
```

> `run` 能打印 `Hello World`，是因为真的 `fork` 了一个子进程并 `exec` 了
> `disk/helloworld` —— 不是程序里 `printf` 的假字符串。

---

## 8. 第 6 步：跑测试，确认环境没问题

```bash
make test
```

✅ 最后几行必须是：

```text
126 项检查，0 个失败。
TEST RESULT: PASS
```

端到端测试（需要 Python 3）：

```bash
python3 tests/cli_test.py
```

✅ 期望：

```text
10/10 个 CLI 场景通过。
CLI RESULT: PASS
```

---

## 9. 第 7 步：十条命令走一遍

重新启动 `./neuromini`，按顺序敲。

### 文件管理

```text
$ list
$ view notes.txt
$ view hello.c
$ copy notes.txt backup.txt
Copied 'notes.txt' to 'backup.txt'.
$ list
$ rename backup.txt notes2.txt
Renamed 'backup.txt' to 'notes2.txt'.
$ delete notes2.txt
Deleted 'notes2.txt'.
$ list
```

### 进程管理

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

> `helloworld` 一启动就结束，所以在 `plist` 里看不到它（已被回收，这是对的）。
> `worker` 会睡 30 秒，专门用来演示 `plist` / `stop`。

### 安全

```text
$ protect notes.txt alice
Error: protect failed: permission denied.     ← 你是 guest，没资格

$ login root root
Logged in as root

$ protect notes.txt alice
'alice' may now view and run 'notes.txt'.

$ login guest guest
Logged in as guest
$ view notes.txt
Error: view failed: permission denied.

$ login alice 1234
Logged in as alice
$ view notes.txt                              ← 可以看

$ login root wrong
Error: login failed: authentication failed.
$ view notes.txt                              ← 仍然可以看：失败登录没踢掉 alice
```

---

## 10. 第 8 步：加分项演示

`unprotect`（root 专用）：

```text
$ login root root
$ unprotect notes.txt
'notes.txt' is no longer protected.
$ login guest guest
$ view notes.txt        ← 所有人又能看了
```

启动信息（加分项）：就是第 1 节那五步 + 每个文件的大小 + Disk Image 用量。

---

## 11. 第 9 步：故意让它失败

| 命令 | 期望输出 | 说明 |
|---|---|---|
| `run` | `Usage: run <file>` | 参数不够 |
| `run no-such-file` | `Error: run failed: not found.` | 文件不存在 |
| `run notes.txt` | `Error: run failed: invalid argument.` | 数据文件不能 run |
| `stop abc` | `Error: PID must be a positive integer.` | 参数非法 |
| `stop 99` | `Error: stop failed: not found.` | ID 不存在 |
| `login` | `Usage: login <user> <password>` | 参数不够 |
| `protect notes.txt` | `Usage: protect <file> <user>` | 参数不够 |
| `unknown` | `Error: No such command 'unknown'.` | 未知命令 |

---

## 12. 第 10 步：改代码的工作流

```bash
make            # 只重编改过的文件
make test       # 126 项回归测试
```

- 改 `.c`：只重编那一个。
- 改 `.h`：所有 include 它的文件都会重编（`-MMD -MP` 记着依赖）。
- 彻底重来：`make clean && make`。

**每次改完必须跑 `make test`**——你改安全模块，文件模块的测试会告诉你有没有改坏。

想开内存检查：

```bash
gcc -g -std=c11 -Wall -Wextra -Wpedantic -D_POSIX_C_SOURCE=200809L \
    -fsanitize=address,undefined -Iinclude \
    tests/test_neu.c src/common.c src/file_system.c src/neuboot.c \
    src/process.c src/security.c -o /tmp/test_asan && ASAN_OPTIONS=detect_leaks=1 /tmp/test_asan
```

---

## 13. 第 11 步：提交前自检

```text
[ ] make clean && make          → 0 error / 0 warning
[ ] make test                   → 126 项检查，0 个失败
[ ] python3 tests/cli_test.py    → 10/10
[ ] ./neuromini 手动跑一遍第 9、10、11 步
[ ] 只改了自己负责的那一个 .c（或全组同意的文件）
[ ] 视频：四人出镜，≤15 分钟，拍到启动 + 十条命令 + 两个加分项
[ ] 打包：全部 .c/.h + 视频，不含 .o/.d/neuromini/disk 里的可执行文件
```

---

## 14. 速查

```bash
wsl                                      # 从 PowerShell 进 Ubuntu
cd "/mnt/d/operation system/NeuMiniOS"   # 进项目
make clean && make                       # 编译
make test                                # 126 项测试
./neuromini                              # 运行
```

```text
# 演示最常打的
list
run helloworld
run worker
plist
stop 1
login root root
protect notes.txt alice
unprotect notes.txt
exit
```

**演示账号**：`guest/guest`（开机默认）、`root/root`（唯一能 protect）、`alice/1234`。

---

## 15. 卡住了怎么办

1. 先查 [SETUP.md](SETUP.md) 第 5 节的排错表。
2. 看错误是**编译期**还是**运行期**：
   - 编译期 → 参数/头文件/宏问题
   - 运行期 → 多半是 `disk/` 里少了东西，或者不在项目根目录跑
3. 还是不行：`make clean && make && make test` 三连，然后把完整输出发给组里。
