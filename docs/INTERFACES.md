# NeuMiniOS 接口约定

本文件是四人并行开发的接口合同。除非全组同意，不要修改已有函数签名。

**当前状态（0.2.0）**：四个子系统都已实现，`make` / `make test` / `make smoke` 都能通过。
`include/` 下的签名与骨架阶段完全一致，只新增了一个内部头文件 `neu_image.h`
（镜像格式），没有改动任何原有声明。

## 1. 状态码

所有模块统一返回 `include/neu_common.h` 中的状态码：

| 状态码 | 含义 | 典型场景 |
|---|---|---|
| `NEU_OK` | 成功 | |
| `NEU_ERR_INVALID` | 参数非法 / 内容非法 | 名称为空、超过 49 字符、PID ≤ 0、镜像格式错误 |
| `NEU_ERR_NOT_FOUND` | 找不到 | 文件不存在、PID 不存在 |
| `NEU_ERR_FULL` | 容量已满 | 文件表 10 个槽位用完、进程表 16 条用完 |
| `NEU_ERR_NOMEM` | 内存不足 | `malloc` 失败 |
| `NEU_ERR_NOT_IMPLEMENTED` | 未实现 | 0.2.0 已不再使用，保留给后续扩展 |
| `NEU_ERR_PERMISSION` | 权限不足 | 见第 3 节 |
| `NEU_ERR_CONFLICT` | 名字冲突 | 目标文件已存在、复制到自身 |
| `NEU_ERR_IO` | I/O 错误 | 预留给真正的磁盘 I/O |

CLI 用 `neu_status_string()` 把状态码翻译成文本；模块内部不要自己拼接状态文字。

## 2. File Management（`src/file_system.c`）

声明在 `include/file_system.h`，实现为内存文件表：

- 固定 `NEU_MAX_FILES`（10）个槽位，每个文件一份独立 `malloc` 缓冲区，按字节精确保存（不补 `'\0'`，二进制镜像原样保存）。
- 文件名必须是 1～49 个字符（`NEU_MAX_NAME_LEN - 1`）。**超长名字返回 `NEU_ERR_INVALID`，不会被截断**，否则 `copy a b...` 会静默改名。
- 启动时 `fs_init()` 会写入 7 个演示文件：`notes.txt`、`todo.txt`、`sys.bin`、`empty.bin`、`bad.bin`、`demo.bin`、`trunc.bin`。它们覆盖了正常路径和全部失败路径，答辩演示直接用。
- 槽位复用：删除后槽位立刻可以被下一次复制使用。

| 函数 | 行为 | 可能的错误 |
|---|---|---|
| `fs_list()` | 打印 `Files: n/10 in use`、`NAME`、`SIZE` 表格 | `PERMISSION` |
| `fs_view(name)` | 文本文件原样输出；二进制文件打印十六进制 + ASCII；空文件打印 `(empty file)` | `INVALID` `NOT_FOUND` `PERMISSION` |
| `fs_delete(name)` | 释放缓冲区、清空槽位，打印 `Deleted 'x'.` | `INVALID` `NOT_FOUND` `PERMISSION` |
| `fs_copy(src, dst)` | 新分配一份缓冲区并复制内容，打印 `Copied 'a' to 'b'.` | `INVALID` `NOT_FOUND` `CONFLICT` `FULL` `NOMEM` `PERMISSION` |
| `fs_rename(old, new)` | 只改名字，不搬数据 | `INVALID` `NOT_FOUND` `CONFLICT` `PERMISSION` |
| `fs_read(name, &data, &size)` | 返回借用指针 | `INVALID` `NOT_FOUND` |

### `fs_read()` 所有权（不变）

- 成功时 `*data` 指向文件系统内部缓冲区，调用者 **不能** `free()`。
- 文件系统被修改（删除、改名、复制导致重分配）或 `fs_shutdown()` 后，指针失效。
- 需要长期保存时必须自己 `malloc` + 复制。进程管理模块就是这么做的。

### `fs_read()` 不做权限检查

`fs_read()` 是给 NeuBoot 用的内部读取接口，权限由调用方在操作入口检查
（`neuboot_run()` 已经调用了 `security_check("run", ...)`）。
其它 CLI 命令走的是 `fs_list/view/delete/copy/rename`，这些函数自己检查权限。

## 3. Security（`src/security.c`）

声明在 `include/security.h`，实现为一个显式的权限模型：

### 3.1 会话用户

- 默认用户 `student`。
- 启动时从环境变量 `NEUMINIOS_USER` 读取；未设置、为空或未知时回退到 `student`，未知用户会打印一行提示。
- 三个角色：

| 用户 | 权限位 | 说明 |
|---|---|---|
| `guest` | read | 只能 `list` / `view` / `plist` |
| `student` | read + write + exec | 默认角色，除受保护文件外都能操作 |
| `admin` | read + write + exec + admin | 可以修改受保护文件 |

切换演示：

```powershell
$env:NEUMINIOS_USER = "guest"; .\neuromini.exe     # 只读
$env:NEUMINIOS_USER = "admin"; .\neuromini.exe     # 可删除 sys.bin
Remove-Item Env:\NEUMINIOS_USER                    # 回到 student
```

```bash
NEUMINIOS_USER=guest ./neuromini
NEUMINIOS_USER=admin ./neuromini
```

### 3.2 操作 → 权限

| 操作名 | 需要的权限 | 由谁调用 |
|---|---|---|
| `list` | read | `fs_list()` |
| `view` | read | `fs_view()`、`fs_copy()`（读源文件） |
| `plist` | read | `process_list()` |
| `copy` | write | `fs_copy()`（建目标文件） |
| `delete` | write | `fs_delete()` |
| `rename` | write | `fs_rename()`（旧名和新名都检查） |
| `run` | exec | `neuboot_run()` |
| `stop` | exec | `process_stop()` |

未知操作名返回 `NEU_ERR_INVALID`。权限不足返回 `NEU_ERR_PERMISSION`。

### 3.3 受保护资源

`sys.bin`、`kernel.bin` 是系统文件：任何 **write 类** 操作（`delete`/`rename`/`copy`）
在非 admin 会话下都会被拒绝；`view`、`run` 仍然允许（它们只需要 read / exec）。

### 3.4 还没有登录命令

CLI 只保留课件要求的 8 个命令，不擅自增加 `login`。等安全模块负责人实现真正的认证后，
只需要改 `security_init()` 和用户表，接口不用动。

## 4. Process Management（`src/process.c`）

声明在 `include/process.h`。

- 进程表是单链表，最多 `NEU_MAX_PROCESSES`（16）个进程，超出返回 `NEU_ERR_FULL`。
- PCB 保存 `pid`、`name`、`state`、`image`（**自己复制的一份**）、`image_size`、`next`。
- `next_pid` 从 1 开始单调递增，不复用。每次 `run` 都是新进程。
- 状态：`PROCESS_READY`（创建后）→ `PROCESS_STOPPED`（`stop` 之后）。`RUNNING`、`TERMINATED` 已定义但当前没有命令会进入。

| 函数 | 行为 | 可能的错误 |
|---|---|---|
| `process_list()` | 打印 `Processes: n/16` 和 `PID`/`STATE`/`SIZE`/`NAME` 表格 | `PERMISSION` |
| `process_stop(pid)` | 把状态改成 `STOPPED`，打印 `PID x ('name') stopped.`；重复 stop 返回 `NEU_OK` 并提示已经停止 | `INVALID` `NOT_FOUND` `PERMISSION` |
| `process_create(...)` | 分配 PCB + 复制镜像 + 分配 PID + 追加到链表尾 | `INVALID` `FULL` `NOMEM` |

### `process_create()` 所有权（不变）

- `image` 是临时借用指针，函数返回后调用者可以随意释放。
- 成功时通过 `out_pid` 返回正整数 PID；失败时不写 `out_pid`，不会返回未初始化的值。
- 进程退出（`process_shutdown()`）时统一释放镜像和 PCB。

## 5. NeuBoot（`src/neuboot.c`）

声明在 `include/neuboot.h`。加载链路：

```text
neuboot_run(filename)
  1. 参数检查（非空、长度 < 50）
  2. security_check("run", filename)          -> 需要 exec 权限
  3. fs_read(filename, &image, &size)         -> 借用指针，不复制
  4. 空镜像检查
  5. neu_image_validate(image, size, &info, &reason)   -> 校验头部
  6. process_create(filename, image, size, &pid)       -> 由进程模块复制
  7. 打印 [BOOT] Loaded '<file>' as PID <pid>.
```

NeuBoot 只负责 **装载、校验、交接**：不遍历文件表、不实现调度、不执行镜像。

### 5.1 镜像格式（临时约定，待老师确认）

> ⚠️ 课程材料没有规定 NeuBoot 的二进制格式。下面这套格式是全组自定的**临时约定**，
> 全部集中在 `include/neu_image.h` 和 `src/neu_image.c`。老师一旦给出正式格式，
> 只改这两个文件即可，其它模块只看到「字节 + 长度」。
> 答辩时要明确说明这一点，不要假装它是官方格式。

所有多字节字段都是小端序，头部固定 24 字节：

| 偏移 | 长度 | 字段 | 说明 |
|---|---|---|---|
| 0 | 4 | magic | `'N' 'E' 'U' 'B'` |
| 4 | 2 | version | 必须是 1 |
| 6 | 2 | header size | 必须是 24 |
| 8 | 4 | entry point | 非 0，演示镜像用 `0x00001000` |
| 12 | 4 | payload size | 必须等于总长度 − 24 |
| 16 | 4 | payload checksum | payload 的 FNV-1a 32 位校验和 |
| 20 | 4 | flags | 必须是 0 |

### 5.2 校验顺序和拒绝原因

| 检查 | `reason` 文本 |
|---|---|
| 数据为空 | `image is empty` |
| 长度 < 24 | `image is shorter than the 24-byte header` |
| magic 不对 | `bad magic (not a NeuMiniOS image)` |
| version ≠ 1 | `unsupported format version` |
| header size ≠ 24 | `unexpected header size` |
| flags ≠ 0 | `unsupported image flags` |
| entry = 0 | `entry point is zero` |
| payload > 4 MiB | `payload is larger than the 4 MiB limit` |
| 长度与 payload size 不符 | `payload size does not match the image length (truncated or trailing data)` |
| payload = 0 | `payload is empty` |
| 校验和不符 | `payload checksum mismatch (corrupt image)` |

失败时 NeuBoot 先打印 `[BOOT] Rejected '<file>': <reason>.`，再把状态码交回 CLI。

### 5.3 演示文件对应关系

| 文件 | 演示的路径 |
|---|---|
| `demo.bin` | 正常：合法镜像，加载成功 |
| `empty.bin` | 失败：空文件 |
| `bad.bin` | 失败：magic 不对 |
| `trunc.bin` | 失败：截断（长度与 payload size 不符） |
| `notes.txt` | 失败：普通文本被当成镜像 |
| `sys.bin` | 失败：受保护/非镜像文件；`delete`/`rename` 演示权限拒绝 |

## 6. CLI 输出约定

模块自己打印成功信息（`Deleted 'x'.`、`Copied ...`、`[BOOT] ...`），
CLI 只在失败时补一行统一格式：

```text
Error: <命令> failed: <状态文本>.
```

参数错误由 CLI 打印：

```text
Usage: <命令> <参数>
Error: PID must be a positive integer.
Error: too many arguments.
Error: input line is too long.
Error: No such command '<命令>'.
```

## 7. 集成验收

```text
正常路径：help、list、view notes.txt、copy notes.txt dup.txt、rename dup.txt dup2.txt、
          delete dup2.txt、run demo.bin、plist、stop 1、exit
失败路径：run、run missing.bin、run empty.bin、run bad.bin、run trunc.bin、
          copy 到已存在的文件、delete sys.bin、stop abc、stop 99、unknown
权限路径：NEUMINIOS_USER=guest 下 delete/run/stop 被拒绝
```

## 8. 测试

| 命令 | 作用 |
|---|---|
| `make` | 编译到 `neuromini`（Windows 下自动加 `.exe`） |
| `make test` | 编译并运行 `tests/test_neu.c` 模块测试（返回码 + 数据正确性） |
| `make smoke` | 用 `tests/smoke_input.txt` 跑一遍 CLI，肉眼看输出 |
| `make check` | `test` + `smoke` |
| `python3 tests/cli_test.py` | 可选的端到端测试：真正启动程序，断言用户看到的输出（标准库，无依赖） |
