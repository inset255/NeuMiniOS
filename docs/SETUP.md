# 环境搭建与运行（参考手册）

> 想一步步跟着做 → [TUTORIAL.md](TUTORIAL.md)
> 想知道四个人怎么分工 → [MODULES.md](MODULES.md)

---

## 0. 先说清楚：只能跑在 Linux 上

作业原文：

> "NeuMiniOS MUST be hosted on top of an existing Linux Host Operating System.
> All code should be compiled to run on the Linux Host OS."

这不是选择题。`run` 用的是 `fork()` + `execl()`，`NeuBoot` 用的是 `opendir()`，
**这些在 Windows 原生环境里不存在**：

| 环境 | 能不能编译 | 能不能运行 |
|---|---|---|
| WSL2 + Ubuntu | ✅ | ✅ **推荐** |
| 原生 Linux 机器 | ✅ | ✅ |
| Windows + MSYS2/MinGW | ❌（没有 `fork`） | ❌ |
| Windows + Visual Studio | ❌ | ❌ |

所以下面的路线都走 WSL。

> ### ⚠️ 最常见的错误：在 PowerShell 里敲 Linux 命令
>
> ```text
> PS D:\operation system> cd "/mnt/d/operation system/NeuMiniOS"
> Set-Location: 找不到路径"D:\mnt\d\operation system\NeuMiniOS"   ← PowerShell 把 /mnt/d 当成了 D:\mnt\d
> PS D:\operation system> make
> make: 术语 'make' 不会被识别为 cmdlet ...                       ← Windows 里没有 make
> PS D:\operation system> ./neuromini
> ./neuromini: 术语 ... 不会被识别为 cmdlet ...                    ← 而且这是 Linux 程序，Windows 跑不了
> ```
>
> **三条出路**（任选一条）：
>
> ```powershell
> .\run.ps1        # 仓库根目录的启动器：自动进 WSL → make → 运行
> ```
>
> ```powershell
> wsl -d Ubuntu --cd "D:\operation system\NeuMiniOS" ./neuromini   # 一行直达，不重新编译
> ```
>
> ```powershell
> wsl                # 进 WSL，提示符变成 xxx@xxx:~$
> # 然后在 WSL 里：
> cd "/mnt/d/operation system/NeuMiniOS" && make && ./neuromini
> ```

---

## 1. 安装 WSL2 + Ubuntu（一次性）

管理员 PowerShell：

```powershell
wsl --install -d Ubuntu
```

重启 → 首次启动 Ubuntu 时设置 Linux 用户名和密码（**输密码时屏幕不显示**，正常）。

验证（回到 Windows PowerShell）：

```powershell
wsl -l -v
```

✅ 要看到 `VERSION` 是 **2**。是 1 就执行 `wsl --set-version Ubuntu 2`。

---

## 2. 安装编译工具（一次性）

进入 Ubuntu：

```powershell
wsl
```

```bash
sudo apt update
sudo apt install -y build-essential python3
gcc --version      # 期望 gcc (Ubuntu ...) 13.x 或更高
make --version     # 期望 GNU Make 4.x
```

> 本项目只用标准 C + POSIX，**不需要任何第三方库**。

---

## 3. 编译、运行、测试

```bash
cd "/mnt/d/operation system/NeuMiniOS"   # 路径有空格，引号不能省
make                                      # 编译 neuromini + disk/ 里的两个演示程序
./neuromini                               # 默认从 ./disk 装载
```

期望输出：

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

其他入口：

| 命令 | 作用 |
|---|---|
| `make` | 编译（增量） |
| `make clean` | 清干净（含 `/tmp/neu_run_*`） |
| `make run` | 编译并运行 |
| `make test` | 126 项模块测试 |
| `make smoke` | 用预设输入跑一遍 |
| `make check` | `test` + `smoke` |
| `./neuromini /path/to/folder` | 从别的文件夹装载 |
| `python3 tests/cli_test.py` | 10 个端到端场景（Python 3 标准库） |

**基线（2026-12-07 实测，GCC 15.2.0 / GNU Make 4.4.1）**：0 warning、
`126 项检查，0 个失败`、`10/10 个 CLI 场景`、ASan/UBSan/Leak 无报告。

---

## 4. VS Code 怎么用

**推荐：WSL Remote**（左下角绿色按钮 → Connect to WSL），然后打开
`/mnt/d/operation system/NeuMiniOS`。

仓库自带 `.vscode/tasks.json`：

- `Ctrl + Shift + B` → 编译
- `Terminal → Run Task → run NeuMiniOS` → 运行
- `Terminal → Run Task → test NeuMiniOS` → 跑测试

> 在 Windows 本地打开这个文件夹，任务会直接报 "make 不是内部或外部命令"，
> 因为 Windows 下没有 make。一定要连 WSL 打开。

---

## 5. 排错表

| 现象 | 原因 | 解决 |
|---|---|---|
| `make: command not found` | 没装编译工具 | `sudo apt install -y build-essential` |
| `implicit declaration of 'fork' / 'kill' / 'opendir'` | `-std=c11` 隐藏 POSIX | 确认 `CPPFLAGS` 里有 `-D_POSIX_C_SOURCE=200809L` |
| `implicit declaration of 'usleep'` | POSIX 2008 移除了 `usleep` | 改用 `nanosleep`（`<time.h>`） |
| `make: No rule to make target 'disk/helloworld'` | 源文件名 ≠ 产物名 | `Makefile` 里用显式规则（`disk/hello.c → disk/helloworld`） |
| `Makefile: missing separator` | recipe 行被改成空格 | recipe 必须以 **TAB** 开头 |
| `No rule to make target 'src/main.o'` | 不在项目根目录 | `cd` 到有 `Makefile` 的目录 |
| `./neuromini: No such file` | 还没编译 | 先 `make` |
| `opendir` 打开失败 / list 是空的 | 装载文件夹路径不对 | 默认是 `./disk`，用 `./neuromini <folder>` 指定 |
| `run` 之后没有 Hello World | 没编译出 `disk/helloworld` | `make`（会自动编） |
| `execl` 返回 `EACCES` | `/tmp` 文件没有 x 位 | 确认 `process.c` 里有 `chmod(path, 0700)` |
| 提示符重复打印两次 | fork 前没 `fflush(stdout)` | 在 `fork()` 前加 `fflush(stdout)` |
| 跑 5 次就 `capacity full` | 没回收僵尸进程 | 用 `waitpid(..., WNOHANG)` 回收 |
| Windows 下双击 exe 报错 | 本项目不能跑在 Windows | 用 WSL |
| `cd /mnt/d/...` 报 `No such file` | 路径有空格没加引号 | `cd "/mnt/d/operation system/NeuMiniOS"` |
| 在 PowerShell 里敲 `make` 报找不到 | PowerShell 里没有 make | 先 `wsl` 进去 |

---

## 6. 交付物 vs 本机产物

| 路径 | 是否提交 | 说明 |
|---|---|---|
| `src/*.c` `include/*.h` | ✅ **必须** | 作业要求的全部源码 |
| `disk/notes.txt` `disk/hello.c` `disk/worker.c` | ✅ | 装载用的素材（数据文件 + 程序源码） |
| `Makefile` `README.md` `docs/` `tests/` | ✅ | 构建脚本、文档、测试 |
| `演示视频.mp4` | ✅ **必须** | ≤15 分钟，四人出镜 |
| `neuromini` `src/*.o` `src/*.d` | ❌ gitignore | 编译产物，交了也没用 |
| `disk/helloworld` `disk/worker` | ❌ gitignore | `make` 生成，提交前删掉 |
| `.tools/` `.vscode/` | ❌ | 本机工具链和编辑器配置 |

提交打包命令（在项目根目录）：

```bash
make clean
zip -r NeuMiniOS.zip . -x '.git/*' '.tools/*' '.vscode/*' 'dist/*' 'neuromini' '*.o' '*.d'
```

> 打包后**自己解压到干净目录再 `make && make test` 一遍**，确认没漏文件。
