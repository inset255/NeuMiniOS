# NeuMiniOS 启动速查（一页纸）

只想把程序跑起来、看它长什么样 → 看这一页就够。

- 从零装环境（WSL、编译工具） → [TUTORIAL.md](TUTORIAL.md)
- 完整参考手册 + 排错 → [SETUP.md](SETUP.md)
- 四个人各改什么 → [MODULES.md](MODULES.md)

---

## 0. 前提：只能在 WSL / Linux 里跑

0.3.0 的 `run` 命令用真实的 `fork()` + `execl()`，**Windows 的 PowerShell / CMD 里没有这个系统调用**，
所以不能直接双击 `neuromini`，也不能在 Windows 终端里 `.\neuromini`。必须进 WSL。

> 旧版本（0.2.0）的 `build.ps1` / `run.ps1` 是给 Windows 原生编译用的，0.3.0 已经删掉。
> 现在仓库根目录的 `run.ps1` 换成了**一个 WSL 启动器**（进 WSL → `make` → `./neuromini`），
> 可以直接在 PowerShell 里用。

---

## 1. 三种启动方式

### 方式一：PowerShell 里一行直达

最省事，适合"我就想看一眼"：

```powershell
.\run.ps1
```

它等价于：

```powershell
wsl -e bash -lc "cd '/mnt/d/operation system/NeuMiniOS' && make && ./neuromini"
```

也可以不编译、直接跑已经编好的版本：

```powershell
wsl -d Ubuntu --cd "D:\operation system\NeuMiniOS" ./neuromini
```

`--cd` 直接接受 Windows 路径，**路径里的空格不用转义**。

### 方式二：进 WSL 终端（推荐，日常就这么用）

```powershell
wsl
```

提示符变成 `用户名@主机名:~$` 之后：

```bash
cd "/mnt/d/operation system/NeuMiniOS"
./neuromini
```

三个要点：

| 要点 | 说明 |
|---|---|
| D 盘在哪 | WSL 里挂在 `/mnt/d` |
| 空格怎么办 | **引号不能省**，否则报 `cd: too many arguments` |
| 必须先 cd | 默认从当前目录的 `./disk` 装载，不在项目根目录会找不到文件 |

### 方式三：VS Code 的终端

终端面板右上角 `+` 左边的**下拉箭头** → 选 **Ubuntu (WSL)** → 之后同样 `cd` + `./neuromini`。

---

## 2. 启动成功的标志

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

看到 `$` 就起来了，开始敲命令。

**关键检查点**：`5 file(s), 38524 of 65536 bytes used`。如果是 `0 file(s)`，说明装载文件夹不对（见第 3 节）。

---

## 3. 程序参数

```bash
./neuromini                 # 默认从 ./disk 装载
./neuromini /path/to/folder # 从指定文件夹装载
```

文件夹不存在时**不会崩溃**，会警告后以 0 个文件启动：

```text
[BOOT] 2. loading files from 'nosuchdir'
[BOOT]    warning: cannot open 'nosuchdir'
[BOOT] 3. file list built: 0 file(s), 0 of 65536 bytes used
```

这时 `list` 会显示 `(no files)`，所有文件命令都会失败。

---

## 4. 演示流程（按这个顺序敲）

| 命令 | 预期结果 |
|---|---|
| `help` | 13 条命令列表 |
| `list` | 5 个文件，38524 字节 |
| `view notes.txt` | 文本内容原样输出 |
| `view helloworld` | 二进制 → 十六进制 + ASCII 双栏 |
| `run helloworld` | 真的 fork+exec，打印 `Hello World` 后进程结束 |
| `run worker` | 长驻程序，返回 `worker started (pid N)`，它会睡 30 秒 |
| `plist` | 看到 `worker` 的 **ID** 和 **LINUX PID** 两列 |
| `stop <ID>` | 停掉它，再 `plist` 显示 `No processes running.` |
| `login root root` | 切到 root 用户 |
| `protect notes.txt alice` | 只有 alice 能用这个文件 |
| `unprotect notes.txt` | root 专用，撤销保护 |
| `exit` | 退出，打印 `[BOOT] shutdown.` |

### ⚠️ `stop` 用的是哪个数字

`plist` 的输出有两列数字，别搞混：

```text
$ plist
ID   NAME                 STATE     LINUX PID
1    worker               running   153
```

- **`ID`** = NeuMiniOS 自己的进程号，**`stop` 用这个**
- `LINUX PID` = 操作系统真实的进程号，**只是显示给你看**，不能拿来 `stop`

而且 ID **不是固定从 1 开始的**：如果之前 `run helloworld` 占过 ID 1，那 `worker` 可能就是 ID 2。
所以**每次都以 `plist` 当前显示的为准**，不要写死 `stop 1`。

用错了会看到：`Error: stop failed: not found.`

---

## 5. 退出

```bash
exit
```

或者按 `Ctrl+D`（发送 EOF）。

退出时会打印 `[BOOT] shutdown.`，并清理 `/tmp/neu_run_*` 临时文件。

---

## 6. 改了代码之后

不用分两步，`make run` 就是"编译 + 启动"：

```bash
make run
```

分开做也行：

```bash
make                # 只编译
./neuromini         # 只启动
```

| 命令 | 作用 |
|---|---|
| `make` | 编译 `neuromini` + `disk/` 下两个演示程序 |
| `make run` | 编译并运行 |
| `make test` | 126 项模块测试 |
| `make smoke` | 用 `tests/smoke_input.txt` 跑一遍 |
| `make check` | `test` + `smoke` |
| `make clean` | 清理产物（含 `/tmp/neu_run_*`） |
| `python3 tests/cli_test.py` | 10 个端到端场景 |

---

## 7. 排错表

| 报错 | 原因 | 解决 |
|---|---|---|
| `./neuromini: No such file or directory` | 还没编译，或不在项目根目录 | 先 `make`；用 `pwd` 确认位置 |
| `cd: too many arguments` | 路径有空格没加引号 | `cd "/mnt/d/operation system/NeuMiniOS"` |
| `make: command not found` | 没装编译工具 | `sudo apt install build-essential` |
| 启动后 `0 file(s)` | 装载目录不对 | 确认在项目根目录执行，或显式传 `./neuromini disk` |
| `run` 报找不到程序 | `disk/` 里的可执行文件没编译 | `make`（它会同时编译 `disk/helloworld` 和 `disk/worker`） |
| PowerShell 里 `.\neuromini` 报错 | Windows 没有 `fork()` | 必须走 `wsl`，没有别的办法 |
| `Error: stop failed: not found.` | `stop` 的 ID 不对 | 先 `plist`，用 **ID** 列的数字 |
| `Permission denied (publickey)` | 队友的 SSH 密钥没加到 GitHub | 见 [COLLABORATION.md](COLLABORATION.md) 第 2.4 节 |

---

## 8. 只想验证代码没坏

不打算手动敲命令，只要确认一遍：

```bash
make check && python3 tests/cli_test.py
```

期望看到：

```text
126 项检查，0 个失败。
TEST RESULT: PASS
...
10/10 个 CLI 场景通过。
CLI RESULT: PASS
```

基线（2026-12-07，GCC 15.2.0 / GNU Make 4.4.1）：**0 warning、126 项检查全过、10/10 CLI 场景过**。
