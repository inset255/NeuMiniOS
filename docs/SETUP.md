# NeuMiniOS 环境搭建与启动指南

从一台**什么都没装**的机器，到看见 `neu>` 提示符并跑通演示。

> **课程材料明确要求用 GCC 编译**（只要求 C 语言 + GCC + 可运行的命令行程序，
> 不要求 IDE / CMake / Visual Studio）。所以 **B、C 两条路线是正式路线**，
> 路线 A 只是当前这台开发机上的临时替代手段，不能作为交付依据。

配套文档：

- 完全从零、一步步跟做（推荐新手先看这份） → [TUTORIAL.md](TUTORIAL.md)
- 四个子系统怎么写的 → [WALKTHROUGH.md](WALKTHROUGH.md)
- 本轮改了什么、验证到什么程度 → [../HANDOFF.md](../HANDOFF.md)

---

## 0. 先选路线

| 路线 | 适用场景 | 需要装什么 | 约需时间 |
|---|---|---|---|
| **B：WSL2 + Ubuntu** | 组里标准路径，最接近课程要求，**推荐** | WSL + build-essential | 20 分钟（含重启） |
| **C：Windows 原生 MinGW** | 不想装 WSL | MSYS2 + gcc | 15 分钟 |
| **A：本机现成工具链** | 只在**当前这台开发机**上临时用 | 已经装好了 | 0 分钟 |

> 路线 A 用的是一份临时下载的工具链（`.tools/`，已 gitignore）。
> **它不是交付物**，别人拿不到，所以正式验收必须走 B 或 C。

### 前置条件

- **不需要**任何第三方库、数据库、配置文件。
- **不需要**外部数据文件：7 个演示文件（`notes.txt`、`demo.bin` 等）是程序启动时
  在内存里生成的，所以不存在"从哪个目录启动"的问题，也不会出现"文件丢了"。
- 退出即丢数据，重启又是那 7 个演示文件——这是设计如此，不是 bug。

---

## 路线 A：就在这台机器上，现在就跑

### A1. 直接运行（已经编译好了）

```powershell
cd "D:\operation system\NeuMiniOS"
.\neuromini.exe
```

或者：

```powershell
.\run.ps1
```

看到下面这些就说明启动成功：

```text
NeuMiniOS 0.2.0
Type 'help' for commands.
[SEC] Session user: student
[BOOT] NeuMiniOS boot loader ready (image format v1, 24-byte header).
neu> _
```

输入 `help` 看命令，`exit` 退出。

### A2. 改完代码重新编译

```powershell
cd "D:\operation system\NeuMiniOS"
powershell -NoProfile -ExecutionPolicy Bypass -File .\.tools\local-build.ps1
```

期望输出：

```text
Build succeeded: D:\operation system\NeuMiniOS\neuromini.exe
```

它内部调用 `.tools\zigpy\ziglang\zig.exe cc`（等价于 gcc 的 C11 编译器），
警告级别和 [build.ps1](../build.ps1) 完全一致。

> 如果 `.tools/` 被删了，重新下载：`python .tools\setup_zig.py`（需要能访问 PyPI）。
> 脚本会从 PyPI 拉 `ziglang` 的 wheel 并解包，不需要装 Python 依赖。

---

## 路线 B：WSL2 + Ubuntu（组里标准，推荐）

### B1. 安装 WSL + Ubuntu（一次性，管理员 PowerShell）

```powershell
wsl --install -d Ubuntu
```

重启电脑 → 打开"Ubuntu"（开始菜单能搜到）→ 按提示设置 Linux 用户名和密码。

排错：

- 报"已安装 WSL 但没有发行版" → 单独执行 `wsl --install -d Ubuntu`
- 报虚拟化未开启 → 进 BIOS 打开 VT-x / AMD-V
- 报"拒绝访问" → 不是管理员，或机器组策略限制了 WSL

### B2. 安装编译器（一次性，Ubuntu 终端里）

```bash
sudo apt update
sudo apt install -y build-essential
gcc --version      # 应显示 gcc (Ubuntu ...) 13.x
make --version     # 应显示 GNU Make 4.x
```

### B3. 编译

路径里有空格，**必须加引号**：

```bash
cd "/mnt/d/operation system/NeuMiniOS"
make clean && make
```

期望输出类似：

```text
gcc -Iinclude -std=c11 -Wall -Wextra -Wpedantic -O2 -g -MMD -MP -c src/main.c -o src/main.o
...
gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -g src/*.o -o neuromini
```

**只要出现 warning 就说明有问题**——这个项目在 `-Wall -Wextra -Wpedantic` 下
应该是零警告。

### B4. 启动

```bash
./neuromini
```

### B5. 跑测试（同时验证环境没问题）

```bash
make test     # 期望：152 checks, 0 failure(s).  TEST RESULT: PASS
make smoke    # 跑一遍预设输入，肉眼看输出
```

`make` 能过就说明环境没问题。**参考基线（2026-12-06 实测）：GCC 15.2.0 + GNU Make 4.4.1，
0 warning、152 checks 全过。**

---

## 路线 C：Windows 原生 MinGW

### C1. 安装 MSYS2 的 gcc

1. 到 <https://www.msys2.org/> 下载安装 MSYS2（默认 `C:\msys64`）
2. 打开 **MSYS2 UCRT64** 终端（注意不是 "MSYS2 MSYS"）：

```bash
pacman -Syu                              # 更新，可能需要关掉重开一次
pacman -S --needed mingw-w64-ucrt-x86_64-gcc make
```

3. 把这两个目录加进**系统 PATH**
   （Win + R → `sysdm.cpl` → 高级 → 环境变量 → Path）：

```text
C:\msys64\ucrt64\bin
C:\msys64\usr\bin
```

4. **重开终端**，验证：

```powershell
gcc --version
make --version
```

### C2. 编译 + 启动

两种方式任选：

```powershell
cd "D:\operation system\NeuMiniOS"
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
.\neuromini.exe
```

```powershell
cd "D:\operation system\NeuMiniOS"
make
.\neuromini.exe
```

> Windows 下 `make` 会自动给产物加 `.exe` 后缀（[Makefile](../Makefile) 里用 `OS`
> 判断），所以 `run` / `test` / `smoke` 的路径都是对的。

### C3. VS Code（可选）

仓库自带 `.vscode/` 配置：

- `Ctrl + Shift + B` → 编译（Windows 走 `build.ps1`，WSL 走 `make`）
- `Terminal → Run Task → run NeuMiniOS` → 运行
- F5 → 用 gdb 调试（需要 PATH 里有 gdb；MSYS2 里 `pacman -S mingw-w64-ucrt-x86_64-gdb`）

---

## 启动之后怎么用

### 交互式（手敲）

```text
neu> list
Files: 7/10 in use
  NAME                         SIZE
  notes.txt                     343
  ...
neu> help
neu> exit
```

退出也可以按 `Ctrl + Z` 再回车（发送 EOF）。

### 脚本喂输入（写报告、录屏、做自动演示）

```powershell
# Windows：注意用 ASCII 编码写输入文件
"list`nrun demo.bin`nplist`nexit" | Out-File -Encoding ascii in.txt
.\neuromini.exe < in.txt
```

```bash
# Linux / WSL
printf 'list\nrun demo.bin\nplist\nexit\n' | ./neuromini
```

### 三条内置演示路径

```text
run demo.bin      → 成功：[BOOT] Loaded 'demo.bin' as PID 1.
run bad.bin       → 失败：[BOOT] Rejected 'bad.bin': bad magic (not a NeuMiniOS image).
run trunc.bin     → 失败：[BOOT] Rejected 'trunc.bin': payload size does not match ...
delete sys.bin    → 失败：Error: delete failed: permission denied.
```

### 权限切换

```powershell
$env:NEUMINIOS_USER = "guest"; .\neuromini.exe    # 只读模式
$env:NEUMINIOS_USER = "admin"; .\neuromini.exe    # 可删 sys.bin
Remove-Item Env:\NEUMINIOS_USER                   # 恢复 student
```

```bash
NEUMINIOS_USER=guest ./neuromini
NEUMINIOS_USER=admin ./neuromini
```

### 完整的演示脚本（答辩照着敲）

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

---

## 三条自检：确认真的"从零启动"成功了

| 检查 | 命令 | 期望结果 |
|---|---|---|
| ① 编译干净 | `make` / `build.ps1` | 0 error、**0 warning** |
| ② 模块正确 | `make test` | `152 checks, 0 failure(s). TEST RESULT: PASS` |
| ③ 行为正确 | `python3 tests/cli_test.py` | `12/12 CLI cases passed.`（可选，需要 Python 3） |

写报告、答辩截图建议用 ② 的输出，比"程序能跑"更有说服力。

---

## 常见问题排查

| 现象 | 原因 | 解决 |
|---|---|---|
| `gcc was not found in PATH` | PATH 没生效 | 重开终端；确认 `C:\msys64\ucrt64\bin` 在 PATH 里 |
| `make: command not found` | 没装 make | WSL：`sudo apt install build-essential`；MSYS2：`pacman -S make` |
| `make: *** No rule to make target 'src/main.o'` | 目录不对 | 必须 `cd` 到有 [Makefile](../Makefile) 的目录再 `make` |
| `make` 报 `missing separator` | 编辑 Makefile 时把 TAB 换成了空格 | recipe 行必须以 **TAB** 开头 |
| `wsl --install` 报"拒绝访问" | 非管理员 / 策略限制 | 换管理员 PowerShell；或走路线 C |
| 程序一启动就退出 | 用了 `< 文件`，但文件里没有 `exit` | 结尾加 `exit`，或改手动输入 |
| `cd /mnt/d/operation system/NeuMiniOS` 报 `No such file` | 路径有空格没加引号 | `cd "/mnt/d/operation system/NeuMiniOS"` |
| `.ps1` 报"禁止运行脚本" | 执行策略 | 命令前加 `powershell -NoProfile -ExecutionPolicy Bypass -File ...` |
| Windows 下 `make` 的 `clean` 失败 | `rm` 不在 PATH | 用 `build.ps1`，或手动删 `src\*.o` |
| `.tools\local-build.ps1` 报一堆"缺少字符串终止符" | PowerShell 5.1 把 UTF-8 中文读成 GBK | 脚本内已改为纯 ASCII，如再出现请检查文件编码（需 UTF-8 无 BOM 且内容为英文） |

---

## 一次完整的"从零到答辩"流程

```text
1. 装环境        WSL2 + Ubuntu + build-essential          （路线 B）
2. cd "/mnt/d/operation system/NeuMiniOS"
3. make clean && make       → 确认 0 warning
4. make test                → 确认 152 checks PASS
5. ./neuromini              → 看到 neu> 提示符
6. 按上面的"完整演示脚本"敲一遍（正常 + 失败 + 权限三条路径）
7. 截图 / 录屏存档
```

---

## 交付物 vs 本机产物

| 路径 | 是否提交 | 说明 |
|---|---|---|
| `src/` `include/` `docs/` `tests/` | ✅ 提交 | 源码、文档、测试 |
| `Makefile` `build.ps1` `run.ps1` `.vscode/` | ✅ 提交 | 构建与编辑器配置 |
| `README.md` `HANDOFF.md` | ✅ 提交 | 使用说明、交接文档 |
| `neuromini` / `neuromini.exe` / `*.o` / `*.d` / `*.pdb` | ❌ gitignore | 编译产物，每台机器自己生成 |
| `tests/test_neu.exe`、`tests/.tmp/` | ❌ gitignore | 测试产物 |
| `.tools/` | ❌ gitignore | **本机临时工具链**，删掉不影响交付 |

清理编译产物：

```bash
make clean                                  # Linux / WSL
Remove-Item neuromini.exe,src\*.o,src\*.d   # Windows PowerShell
```
