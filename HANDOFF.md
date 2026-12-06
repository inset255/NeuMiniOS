# NeuMiniOS 项目交接文档

- 更新时间：2026-12-06（第三轮：已在真 GCC 上完成验收）
- 项目路径：`D:\operation system\NeuMiniOS`
- 当前阶段：**四个子系统已实现；已在 WSL2 Ubuntu + GCC 15.2.0 上通过完整验收
  （0 warning / 152 checks / ASan 干净）**
- 版本号：`0.2.0`（`include/neu_common.h` 中的 `NEU_VERSION`）
- 交接对象：下一任开发者 / 小组其他成员

## 1. 一句话总结

上一轮交付的是「CLI 骨架 + 接口合同」，这一轮把四个子系统的占位实现全部补齐：
文件管理、安全、NeuBoot、进程管理都能真正工作，`run demo.bin` 这条链路从头到尾跑通，
并且补了模块级自动测试（152 项）和端到端 CLI 测试（12 个场景），**全部通过**。

**验收状态**：2026-12-06 已在 **WSL2 Ubuntu + GCC 15.2.0 + GNU Make 4.4.1** 上完整跑通：
`make clean && make` 零警告、`make test` 152 项全过、`make smoke` 正常、
Linux 端到端 CLI 12/12、`-fsanitize=address,undefined` 无任何报告。
**之前遗留的「未在真 GCC 上验证」已经消除。**

Windows 侧仍然没有系统级 GCC：本机的 `neuromini.exe` 是用从 PyPI 下载的
`ziglang`（`zig cc`，clang 22.1.8）编译出来的，工具链位于 `.tools/`
（已 gitignore，可以整个删掉，不影响项目）。

## 2. 这一轮做了什么

相对上一份 HANDOFF 的 TODO 清单，逐条完成：

| 上一轮的 TODO | 现在的状态 |
|---|---|
| 文件管理：查找、list、view、delete、copy、rename、fs_read、内存释放 | ✅ 全部实现 |
| 进程管理：PCB、PID、create、plist、stop、镜像复制、退出释放 | ✅ 全部实现 |
| NeuBoot：镜像格式、magic/header/entry/size 校验、失败路径 | ✅ 全部实现（格式是自定的，见第 6 节） |
| 安全：用户、权限检查、拒绝返回 `NEU_ERR_PERMISSION` | ✅ 全部实现（用户来自环境变量，见第 7 节） |
| 没有真实的文件表数据 | ✅ `fs_init()` 预置 7 个演示文件，覆盖正常 + 全部失败路径 |
| 没有单元测试，只有冒烟输入 | ✅ `tests/test_neu.c`（152 项）+ `tests/cli_test.py`（12 场景） |
| 已知问题 5：超长输入行没有清空 | ✅ 整行丢弃并报 `Error: input line is too long.` |
| 已知问题 6：初始化失败不逐级清理 | ✅ 初始化失败按相反顺序逐级 shutdown |

另外顺手做的：

- `Makefile` 加了 `test` / `check` 目标、Windows 下自动补 `.exe` 后缀、`-MMD -MP` 头文件依赖。
- `build.ps1` 改成自动收集 `src/*.c`，不再硬编码文件列表（加了 `neu_image.c` 也不会漏）。
- 新增 `include/neu_image.h` + `src/neu_image.c`：把镜像格式从 NeuBoot 里抽出来，
  变成唯一一处「格式知识」。**原有 5 个头文件的函数签名一个都没改。**

## 3. 验证证据（重要）

### 3.1 已经真实验证过的

**2026-12-06 更新：已在 WSL2 / Ubuntu / GCC 15.2.0 / GNU Make 4.4.1 上完成完整验收。**

| 项目 | 环境 / 命令 | 结果 |
|---|---|---|
| 编译（严格警告） | **GCC 15.2.0**（Ubuntu 15.2.0-16ubuntu1）<br>`make clean && make`，`-std=c11 -Wall -Wextra -Wpedantic -O2 -g` | 0 error，**0 warning** |
| `make` 本身 | **GNU Make 4.4.1** | 变量展开 / `$(wildcard)` / `$(filter-out)` / `.exe` 后缀判断全部正常 |
| `-MMD -MP` 依赖跟踪 | 同上 | `src/*.d` 正常生成，依赖列表正确 |
| 模块级自动测试 | `make test`（真 GCC 编译并运行） | **152 checks, 0 failure(s). TEST RESULT: PASS** |
| 冒烟输入 | `make smoke` | 全部命令输出符合预期 |
| 端到端 CLI 测试 | `python3 tests/cli_test.py`（Linux 侧，Python 3.14.4） | **12/12 CLI cases passed.** |
| 内存 / 未定义行为 | `gcc -fsanitize=address,undefined` + `ASAN_OPTIONS=detect_leaks=1` | 运行通过，**无任何 sanitizer 报告**（无内存错误、无泄漏） |
| Windows 侧 exe | `zig cc`（clang 22.1.8）；`build.ps1` 经 gcc 转发 | 成功产出 `neuromini.exe`，CLI 测试 12/12 |

复现命令（WSL）：

```bash
cd "/mnt/d/operation system/NeuMiniOS"
make clean && make && make test && make smoke
python3 tests/cli_test.py

gcc -g -std=c11 -Wall -Wextra -Wpedantic -fsanitize=address,undefined \
    -Iinclude tests/test_neu.c src/common.c src/file_system.c src/neu_image.c \
    src/process.c src/security.c src/neuboot.c -o /tmp/test_asan && /tmp/test_asan
```

测试覆盖的关键点：

- 镜像格式 10 种非法情况（空、截断、magic、版本、头长度、flags、entry、超大 payload、
  长度不符、checksum），每种都断言了具体的拒绝原因。
- 文件表：满表、名字冲突、复制自身、超长文件名、删除后可复用槽位、受保护文件。
- 进程表：PID 单调递增、满 16 条返回 `NEU_ERR_FULL`、重复 stop、不存在的 PID。
- 深拷贝所有权：`run demo.bin` 创建进程后把 `demo.bin` 删掉，进程仍然完整存在。
- 权限：`guest` / `student` / `admin` 三种会话的行为差异。

### 3.2 还没验证过的

1. **Windows 原生 GCC（MSYS2/MinGW）下的 `make`。** `build.ps1` 用 gcc 转发验证过能产出
   `.exe`，但没在装了真 MinGW 的 Windows 上跑过 `make`（Linux 下的 `make` 已验证）。
   组里如果有人在 Windows 用 `make`，跑一次 `make clean && make` 确认即可。
2. **32 位 / 大端 / 老编译器。** 代码按 C11 + 小端明确编码，理论上没问题，但没有实测。
3. **valgrind 交叉验证。** ASan / UBSan / LeakSanitizer 已经干净，但没有用 valgrind
   再验一遍（非必需）。
4. **没有在 32 位 / 大端 / 老编译器上试过。** 代码按 C11 + 小端明确编码，理论上没问题。

### 3.3 课程材料核对结论（2026-12-06 补充）

通读五份材料后的结论：

1. **只要求三件事**：C 语言、GCC 编译、能运行的命令行程序。
2. **没有要求** IDE、Visual Studio、`.sln`、CMake、在线平台或特定目录结构。
3. starter 包 `README.txt` 的示例命令是 `gcc -Wall -Wextra part1.c -o part1`，
   和本项目的 `-std=c11 -Wall -Wextra -Wpedantic` 是同一路子（本项目更严格）。

由此推出两条结论：

- `include/ + src/ + Makefile` 这种普通 C 工程结构**符合材料要求**，
  不需要（也不该）为了"看起来正式"而引入 `.sln` / `CMakeLists.txt`。
- **GCC 验证不是"可选优化"，是验收条件。** 见 3.2 第 1 条。

## 4. 当前文件结构

```text
NeuMiniOS/
├── .gitignore
├── .vscode/                  # 编译/运行/调试配置（未改动，仍然可用）
├── Makefile                  # all / test / smoke / check / run / clean
├── build.ps1                 # Windows 原生 gcc 编译（自动收集 src/*.c）
├── run.ps1
├── README.md                 # 面向使用者的说明 + 真实输出样例
├── HANDOFF.md                # 本文件
├── docs/
│   ├── TUTORIAL.md           # 从零开始教程（装 WSL → 编译 → 运行 → 演示）
│   ├── SETUP.md              # 环境搭建与启动（WSL / Windows / 本机三条路线 + 排错）
│   ├── WALKTHROUGH.md        # 四个子系统讲解 + 答辩问答 + 建议的实验
│   └── INTERFACES.md         # 接口合同：状态码/所有权/权限模型/镜像格式/测试
├── include/
│   ├── neu_common.h          # 状态码、NEU_MAX_FILES、NEU_MAX_PROCESSES、版本号
│   ├── file_system.h         # 未改动
│   ├── security.h            # 未改动
│   ├── process.h             # 未改动
│   ├── neuboot.h             # 未改动
│   └── neu_image.h           # 新增：镜像格式定义与校验
├── src/
│   ├── main.c                # CLI：解析、分发、参数校验、长行处理、逐级初始化
│   ├── common.c              # 状态码 → 文本（未改动）
│   ├── file_system.c         # 内存文件表（7 个演示文件）
│   ├── security.c            # 权限位 + 角色 + 受保护资源
│   ├── process.c             # PCB 单链表
│   ├── neuboot.c             # 装载、校验、交接
│   └── neu_image.c           # 镜像编解码 + FNV-1a 校验
└── tests/
    ├── test_neu.c            # 模块级测试，152 项检查
    ├── smoke_input.txt       # 冒烟输入（已扩充）
    └── cli_test.py           # 端到端 CLI 测试，12 个场景
```

（`.tools/` 是本机临时工具链，已 gitignore，可以删除，不属于交付物。）

## 5. 当前实际运行状态（真实输出）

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
```

失败路径也都是「具体原因 + 统一状态行」两条：

```text
neu> run bad.bin
[BOOT] Rejected 'bad.bin': bad magic (not a NeuMiniOS image).
Error: run failed: invalid argument.
neu> delete sys.bin
Error: delete failed: permission denied.
neu> stop abc
Error: PID must be a positive integer.
```

### 演示文件一览

| 文件 | 大小 | 用途 |
|---|---|---|
| `notes.txt` | 343 | 文本，演示 `view` / `copy` / `rename` / `delete` |
| `todo.txt` | 247 | 文本 |
| `sys.bin` | 94 | 受保护文件，演示 `delete`/`rename`/`copy` 权限拒绝 |
| `empty.bin` | 0 | 空文件，`run` 失败 |
| `bad.bin` | 47 | 非镜像，`run` 失败（magic） |
| `demo.bin` | 126 | 合法镜像，`run` 成功 |
| `trunc.bin` | 40 | 截断镜像，`run` 失败（长度不符） |

## 6. 镜像格式（**临时约定，必须找老师确认**）

这是这一轮最重要的「假设」，答辩时要说清楚：

> 课程材料没有规定 NeuBoot 的镜像格式，我们自己定了一套 24 字节头部的格式，
> 全部集中在 `include/neu_image.h` 和 `src/neu_image.c`；老师给出正式格式后只改这两个文件。

小端序，头部 24 字节：

| 偏移 | 长度 | 字段 |
|---|---|---|
| 0 | 4 | magic = `'N','E','U','B'` |
| 4 | 2 | version = 1 |
| 6 | 2 | header size = 24 |
| 8 | 4 | entry point（非 0） |
| 12 | 4 | payload size（= 总长度 − 24） |
| 16 | 4 | payload 的 FNV-1a 32 位校验和 |
| 20 | 4 | flags = 0 |

校验顺序与拒绝原因见 `docs/INTERFACES.md` 第 5.2 节。

## 7. 安全模型

- 默认用户 `student`；`NEUMINIOS_USER` 环境变量可切到 `guest` / `admin`。
- 权限位：read / write / exec / admin；操作 → 权限的映射表在 `src/security.c`。
- 受保护资源：`sys.bin`、`kernel.bin` 的 write 类操作只有 admin 能做。
- 权限检查由**各操作模块**在入口调用 `security_check()`，不是 CLI 统一挡。

```powershell
$env:NEUMINIOS_USER = "guest"; .\neuromini.exe   # 只读：delete/run/stop 全部 permission denied
$env:NEUMINIOS_USER = "admin"; .\neuromini.exe   # 可以删除 sys.bin
```

这是演示用的简化模型，**没有真正的登录认证**。如果老师要求登录，建议加
`login` / `logout` 命令并改 `security_init()`，接口不用动。

## 8. 如何编译、运行、测试

### 推荐：WSL2 + Ubuntu（组里的标准路径）

```bash
sudo apt install -y build-essential
cd "/mnt/d/operation system/NeuMiniOS"
make clean && make
make test          # 152 项模块测试
make smoke         # 冒烟输入
./neuromini
```

### Windows 原生

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
.\run.ps1
python tests\cli_test.py     # 可选，端到端测试
```

### 测试一览

| 命令 | 作用 |
|---|---|
| `make test` | 模块级测试（返回码 + 数据正确性），退出码非 0 就是有失败 |
| `make smoke` | 跑一遍预设输入，看人读的输出 |
| `make check` | 两者都跑 |
| `python3 tests/cli_test.py` | 端到端：真启动程序，断言用户看到的文字 |

## 9. 下一步建议

1. ~~在 WSL 里跑 `make clean && make && make test`~~ → **已完成**：GCC 15.2.0，0 warning，152 checks 全过。
2. ~~在 WSL 里补一次 ASan/UBSan 运行~~ → **已完成**：address + undefined + leak 检查无任何报告。
3. **找老师确认镜像格式**；如果和我们的不同，只改 `neu_image.h/.c` 和 `tests/test_neu.c` 的格式断言。
4. 如果老师要求，补 `login` / `logout` 命令和三态认证。
5. 组内分工复审：每个模块负责人 Review 自己那一份 `.c`，特别是错误码选择和打印文案。
6. 排练答辩演示：正常路径 + 失败路径 + 权限路径（README 第 10 节有脚本）。
7. 如果要在 Windows 原生用 `make`（而不是 `build.ps1`），装好 MinGW 后跑一次 `make clean && make`。

## 10. 已知问题和风险

1. **Windows 原生 `make`（MSYS2/MinGW）没有验证过**；Linux 下的 `make` 已经验证通过。
   详见 3.2。
2. **镜像格式是自定的**，不是官方格式，必须向老师确认。
3. **没有磁盘持久化**：文件表在内存里，退出即丢失，重启又是 7 个演示文件。
4. **没有认证**：用户来自环境变量，是演示用的简化。
5. **进程状态只用到 `READY` / `STOPPED`**：没有调度器，`RUNNING` / `TERMINATED` 定义了但用不到。
6. **文件表 / 进程表都是固定上限**（10 / 16），满了返回 `NEU_ERR_FULL`，不会动态扩容。
7. **输入行上限 127 字符**，超长整行丢弃（这是有意的，避免半行被当成命令执行）。
8. **`fs_read()` 返回的借用指针在文件系统被修改后失效**，这是接口合同里写明的；
   目前唯一的调用方是 NeuBoot，它立刻把指针交给进程管理复制，不存在失效窗口。

## 11. 答辩时第三子系统（NeuBoot）要讲什么

老师如果问「`run <file>` 是怎么工作的」，按这条线回答：

```text
CLI 解析 run 和文件名（参数个数校验）
→ NeuBoot 检查文件名非空、长度合法
→ security_check("run", file)           需要 exec 权限
→ fs_read(file, &image, &size)          拿到文件系统里的借用指针，不复制
→ neu_image_validate(...)               校验 magic / 版本 / 头长度 / entry / 长度 / checksum
→ process_create(file, image, size)     进程模块自己复制镜像、分配 PCB、PID、ready 状态
→ 打印 [BOOT] Loaded '<file>' as PID <pid>.
```

失败路径要说全：没有文件名、文件不存在、文件为空、magic 不对、版本不对、
头长度不对、entry 为 0、payload 超过 4 MiB、长度与头不符（截断）、
checksum 不符、内存不足、进程表已满、权限不足。

职责边界要说清楚：

> NeuBoot 只负责装载、校验和交接；不遍历文件表、不实现调度、不执行镜像。
> 格式校验逻辑集中在 `neu_image.c`，是为了老师改格式时只动一个文件。

## 12. 接手检查清单

**已在 2026-12-06 完成并记录（细节见第 3 节）：**

- [x] 在 WSL/Ubuntu 里 `gcc --version`、`make --version` → GCC 15.2.0 / GNU Make 4.4.1
- [x] `make clean && make`，0 error / **0 warning**
- [x] `make test`，`152 checks, 0 failure(s). TEST RESULT: PASS`
- [x] `make smoke`，输出符合预期
- [x] `python3 tests/cli_test.py`，12/12
- [x] `-fsanitize=address,undefined` + leak 检测，无报告

**还需要人来做的：**

- [ ] `./neuromini` 手动跑一遍 README 第 10 节的演示脚本（答辩前排练）
- [ ] 向老师确认镜像格式、是否需要登录认证
- [ ] 各模块负责人 Review 自己的 `.c` 文件
- [ ] 如果要在 Windows 原生用 `make`，先装 MinGW 再验证一次

## 13. 交接结论

现在的交付物是**一个能真正跑起来的 NeuMiniOS**，不再是骨架：

- 8 个必需命令全部有真实行为；
- `run` 的完整链路（CLI → 安全 → 文件 → NeuBoot → 进程）已打通，正常和异常都有输出；
- 有 152 项模块测试和 12 个端到端场景作为回归保护；
- 接口签名与骨架阶段完全一致，只新增了一个 `neu_image.h`。

构建层面的验证已经全部完成（真 GCC / GNU make / ASan+UBSan+LeakSanitizer），
**没有遗留的编译或内存风险**。

下一个接手人该做的事，按优先级：

1. 找老师确认镜像格式（目前唯一的外部不确定项）；
2. 各负责人复审自己的模块，排练答辩演示；
3. 如果老师要求，补 `login` / `logout` 命令和三态认证；
4. 如果要在 Windows 原生用 `make`，装好 MinGW 后再验证一次。
