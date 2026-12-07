# NeuMiniOS 接口合同（0.3.0）

> 这是四个人并行开发的**唯一合同**。函数签名、返回码、所有权规则以本文为准。
> 要改签名 = 全组一起改，改完同步更新这份文档。
>
> 配套：谁负责哪个文件见 [MODULES.md](MODULES.md)；从零跑起来见 [TUTORIAL.md](TUTORIAL.md)。

---

## 1. 版本与依据

| 项 | 值 |
|---|---|
| 版本 | `NEU_VERSION` = `"0.3.0"`（在 `include/neu_common.h`） |
| 依据 | `Operating Systems [Coursework] - 2026-27` + `NeuMiniOS Coursework Guide`（S6–S17） |
| 编译 | `gcc -std=c11 -Wall -Wextra -Wpedantic`，外加 `-D_POSIX_C_SOURCE=200809L` |
| 目标 | 必须跑在 Linux 上（`fork` / `exec` / `opendir` 是 POSIX 系统调用） |

> **为什么必须有 `-D_POSIX_C_SOURCE=200809L`**
> `-std=c11` 是严格 ANSI 模式，glibc 会把 `fork`、`execl`、`waitpid`、`kill`、`opendir`
> 藏起来，编译报 `implicit declaration of function 'kill'`。改 `-std=gnu11` 也能过，
> 但那是 GNU 方言；正确做法是保留 c11、显式声明要哪个版本的 POSIX。

---

## 2. 状态码

所有模块统一返回 `int`，取值来自 `include/neu_common.h`：

| 状态码 | 值 | 含义 | 典型来源 |
|---|---|---|---|
| `NEU_OK` | 0 | 成功 | |
| `NEU_ERR_INVALID` | -1 | 参数非法 / 内容非法 | 名字为空或超长、指针为 NULL、数据文件不能 run |
| `NEU_ERR_NOT_FOUND` | -2 | 找不到 | 文件不存在、进程 ID 不存在 |
| `NEU_ERR_FULL` | -3 | 容量满 | Disk Image 装不下、进程表满 5 个、白名单满 |
| `NEU_ERR_NOMEM` | -4 | 内存不足 | `malloc` 失败 |
| `NEU_ERR_NOT_IMPLEMENTED` | -5 | 未实现 | 保留，0.3.0 已不用 |
| `NEU_ERR_PERMISSION` | -6 | 权限不足 | 受保护文件、非 root 用 protect |
| `NEU_ERR_CONFLICT` | -7 | 名字冲突 | 复制/装载时目标已存在 |
| `NEU_ERR_IO` | -8 | I/O 错误 | 写 `/tmp` 失败、`chmod` 失败 |
| `NEU_ERR_AUTH` | -9 | 认证失败 | 用户名或密码错误 |

**约定**

- 模块**只返回状态码，不打印错误文本**。CLI 用 `neu_status_string()` 拼成
  `Error: <命令> failed: <原因>.`
- 成功时的提示信息由模块自己打印（`Deleted 'x'.`、`'alice' may now ...`），
  这样 CLI 不用知道每个模块的细节。

---

## 3. 容量常量（`include/neu_common.h`）

| 常量 | 值 | 含义 | 依据 |
|---|---|---|---|
| `NEU_MAX_NAME_LEN` | 50 | 文件名/用户名缓冲长度，**最长 49 字符** | 内存安全 |
| `NEU_DISK_SIZE` | 64 KB | 一整块 Disk Image | Guide S8 |
| `NEU_MAX_PROCESSES` | 5 | 最多同时 5 个进程 | Guide S7 |
| `NEU_MAX_USERS` | 8 | 用户表大小 | 演示足够 |
| `NEU_MAX_ACL` | 8 | 一个文件最多授权给 8 个用户 | 演示足够 |

---

## 4. 模块依赖

```text
main.c ──> file_system.h / security.h / process.h / neuboot.h
neuboot.c ──> file_system.h（fs_read）、security.h（security_check）、process.h（process_create）
security.c ──> file_system.h（fs_lookup / fs_protect / fs_unprotect）
file_system.c ──> security.h（security_check）
process.c ──> 谁也不 include（只吃一段内存字节）
```

**三条依赖规则**

1. `process.c` 不认识文件系统：它拿到的是"已经在内存里的程序字节"，由 NeuBoot 递过来。
2. `security.c` 只通过 `fs_lookup` / `fs_protect` / `fs_unprotect` 碰文件数据，
   **不直接改 `FileEntry` 的字段**。
3. `main.c` **不做权限判断**，只解析命令并分发。

---

## 5. 所有权（三条，必须背下来）

### 5.1 `fs_read()` 借出指针

```c
int fs_read(const char *name, const void **data, size_t *size);
```

- 成功时 `*data` 指向 **Disk Image 内部**，调用者**不能 `free()`**。
- 指针在"文件系统被修改（增/删/复制触发压实）"或 `fs_shutdown()` 之后**失效**。
- 只在一次调用链里用，用完立刻交出去；需要跨调用保存必须自己复制。
- **不做权限判断**：`fs_view` 查 `"view"`，`neuboot_run` 查 `"run"`，
  如果在这里固定查一种，就做不到"能 run 不能 view"。

### 5.2 `process_create()` 借入字节

```c
int process_create(const char *name, const void *image, size_t image_size, int *out_pid);
```

- `image` 是**借用**：本函数内部立刻写进 `/tmp` 并 `fork`，返回后调用者可以随意处置。
  进程**不保存**这段内存。
- 成功时通过 `*out_pid` 返回**正整数** ID；失败时**不写** `*out_pid`。
- 内部顺序（S8 最后一条）：写 `/tmp/neu_run_<id>` → `chmod 0700` → `fflush(stdout)` →
  `fork` → 子进程 `execl`。
- 秒退的程序（如 `helloworld`）会被父进程在约 100 ms 内回收，
  长驻程序（如 `worker`）留在表里，供 `plist` / `stop` 使用。

### 5.3 `fs_add()` 复制字节

```c
int fs_add(const char *name, const void *data, size_t size, int executable);
```

- 调用者传的 `data` 是**借用**：函数内部复制进 Disk Image，返回后调用者可以 `free`。
- `executable` 由调用者判断（NeuBoot 读 ELF 头判定）。
- 重名返回 `NEU_ERR_CONFLICT`；Disk Image 放不下返回 `NEU_ERR_FULL`。

---

## 6. File Management

`include/file_system.h` · 负责人：组员 2

| 函数 | 行为 | 主要错误 |
|---|---|---|
| `fs_init()` | 分配 64 KB Disk Image，文件链表清空。**不装载任何文件** | `NOMEM` |
| `fs_shutdown()` | 释放链表节点和 Disk Image | — |
| `fs_list()` | 打印 `NAME / SIZE / TYPE`，受保护的加 `(protected)` | `PERMISSION` |
| `fs_view(name)` | 文本原样输出；二进制打印 `(binary file, N bytes)` + 十六进制；空文件 `(empty file)` | `INVALID` `NOT_FOUND` `PERMISSION` |
| `fs_delete(name)` | 释放节点（字节留空洞，靠压实回收） | `INVALID` `NOT_FOUND` `PERMISSION` |
| `fs_copy(src, dst)` | 深拷贝；**副本继承原件的保护设置** | `INVALID` `NOT_FOUND` `CONFLICT` `FULL` `NOMEM` `PERMISSION` |
| `fs_rename(old, new)` | 改名；安全字段保留；`old == new` 视为成功 | `INVALID` `NOT_FOUND` `CONFLICT` `PERMISSION` |
| `fs_read(name, &data, &size)` | 借出指针（见 5.1） | `INVALID` `NOT_FOUND` |
| `fs_add(name, data, size, executable)` | 装载一个文件 | `INVALID` `CONFLICT` `FULL` `NOMEM` |
| `fs_lookup(name)` | 借出**只读**节点视图，找不到返回 `NULL` | — |
| `fs_protect(name, user)` | 把 user 加进白名单并置 `is_protected`；重复加不报错 | `INVALID` `NOT_FOUND` `FULL` |
| `fs_unprotect(name)` | 清空保护与白名单 | `INVALID` `NOT_FOUND` |
| `fs_count()` / `fs_used()` | 文件个数 / 已用字节数（NeuBoot 打启动信息用） | — |

**名字规则**：`name` 必须非空且长度 < `NEU_MAX_NAME_LEN`（即 ≤ 49 字节），
**超长一律 `NEU_ERR_INVALID`，不截断**（截断会让两个不同名字静默撞车）。

---

## 7. Security

`include/security.h` · 负责人：组员 3

| 函数 | 行为 | 主要错误 |
|---|---|---|
| `security_init()` | 建用户表，并给一个安全的默认会话（内部调用 `security_set_boot_user()`） | — |
| `security_set_boot_user()` | **把会话设成 guest**（无参数，引导阶段专用）。S10 第 4 步由 NeuBoot 显式调用 | `INVALID` |
| `security_shutdown()` | 清空用户表 | — |
| `security_current_user()` | 返回当前用户名，**永不为 NULL** | — |
| `security_login(user, password)` | 校验通过才切换当前用户（等于把前一个人登出） | `INVALID` `AUTH` |
| `security_protect(file, user)` | **非 root 一律 `PERMISSION`**；root 才转发给 `fs_protect` | `PERMISSION` `NOT_FOUND` `INVALID` |
| `security_unprotect(file)` | 同上，root 专用 | `PERMISSION` `NOT_FOUND` `INVALID` |
| `security_check(operation, resource)` | 全系统唯一的授权入口 | 见下 |

### `security_check()` 的语义

- `operation` ∈ `"list"` `"view"` `"delete"` `"copy"` `"rename"` `"run"` `"plist"` `"stop"`。
- `list` / `plist` / `stop` 不针对具体文件，`resource` 传 `NULL`，直接放行。
- 其他操作 `resource` 必须是文件名：
  - 文件不存在 → `NEU_ERR_NOT_FOUND`
  - `run` 但文件是数据文件 → `NEU_ERR_INVALID`
  - 当前是 root → 放行
  - 文件未受保护 → 放行
  - 受保护且当前用户在白名单里 → 放行
  - 否则 → `NEU_ERR_PERMISSION`

### 谁在什么时候调

| 调用方 | 调用 |
|---|---|
| `fs_list` | `security_check("list", NULL)` |
| `fs_view` | `security_check("view", name)` |
| `fs_delete` | `security_check("delete", name)` |
| `fs_copy` | `security_check("copy", source)` |
| `fs_rename` | `security_check("rename", old)` |
| `neuboot_run` | `security_check("run", name)` |

> **不要只在 CLI 里判断权限**。CLI 只负责分发，将来多一个调用方就绕过去了。

### 两个刻意的行为（面谈可能问）

1. **登录失败不改当前用户**：失败路径在校验之后才写 `current_user`，所以前一个会话保留。
2. **非 root 调 `protect`/`unprotect` 一律返回 `PERMISSION`**，即使文件不存在——
   这样非 root 无法用这两个命令探测文件系统里有什么。

### 为什么 `security_set_boot_user()` 不带参数

作业 S10 第 4 步要求 **"Set the logged-in user to guest"**，所以这一步必须是
**引导器主动执行的动作**，不能只靠 `security_init()` 的默认值——
默认值哪天改了，引导器就会静默启动成别的用户。

但如果写成 `security_set_user("guest")`（带参数），任何调用方都能传 `"root"` 免密提权，
安全模块就形同虚设。所以这个接口**固定只能设成 guest**，没有任何参数。

---

## 8. Process Management

`include/process.h` · 负责人：组员 1

| 函数 | 行为 | 主要错误 |
|---|---|---|
| `process_init()` | 清空进程表；ID 从 1 开始 | — |
| `process_shutdown()` | `kill(SIGTERM)` + `waitpid` 收掉所有子进程，删 `/tmp/neu_run_*` | — |
| `process_list()` | 打印 `ID / NAME / STATE / LINUX PID`；空表打印 `No processes running.` | `INVALID` |
| `process_stop(pid)` | 按 **NeuMiniOS ID** 停止；结束后槽位可复用 | `INVALID`（id ≤ 0）`NOT_FOUND` |
| `process_create(...)` | 见 5.2 | `INVALID` `FULL` `NOMEM` `IO` |

**状态**：`PROCESS_RUNNING`（创建后）、`PROCESS_TERMINATED`（已被回收）。
`PROCESS_READY` / `PROCESS_STOPPED` 已定义，当前流程不进入。

---

## 9. NeuBoot

`include/neuboot.h` · 负责人：组员 4

| 函数 | 行为 |
|---|---|
| `neuboot_init(folder)` | 五步：①建 Disk Image ②扫文件夹装载 ③建好文件链表（打印统计）④**调用 `security_set_boot_user()` 把会话设为 guest**（失败则回滚 Disk Image 并返回错误）⑤打印"starting the CLI"。`folder` 为 NULL 或空时用 `"disk"` |
| `neuboot_run(filename)` | 顺序：`security_check("run")` → `fs_read` → `process_create` → 打印 `[BOOT] Loaded '<x>' as PID <n>.` |
| `neuboot_shutdown()` | 打印 `[BOOT] shutdown.` 并调用 `fs_shutdown()` |

**注意**

- `main.c` **不再调 `fs_init()`**：建 Disk Image 是引导器的第 1 步。
- `run` **不再校验"镜像格式"**：执行的是真正的 Linux 可执行文件，能不能跑由 `exec` 决定。
- 判断"是不是程序"的方法自选：这里读前 4 字节看是否 `0x7f 'E' 'L' 'F'`，不看后缀。

---

## 10. CLI 输出约定

| 场景 | 格式 | 打印者 |
|---|---|---|
| 提示符 | `$ ` | `main.c` |
| 成功 | 模块自己决定，如 `Deleted 'x'.` | 模块 |
| 失败 | `Error: <命令> failed: <状态文本>.` | `main.c` |
| 参数错误 | `Usage: <命令> <参数>` | `main.c` |
| PID 非法 | `Error: PID must be a positive integer.` | `main.c` |
| 参数太多 | `Error: too many arguments.` | `main.c` |
| 输入行过长 | `Error: input line is too long.` | `main.c` |
| 未知命令 | `Error: No such command '<cmd>'.` | `main.c` |

---

## 11. 测试入口

| 命令 | 在测什么 |
|---|---|
| `make test` | 126 项模块检查：装载、文件链表、权限矩阵、fork/exec、5 个上限 |
| `make smoke` | 用 `tests/smoke_input.txt` 跑一遍十条命令，眼看输出 |
| `python3 tests/cli_test.py` | 10 个端到端场景，断言用户看到的文字（只能 Linux/WSL 跑） |

**都在项目根目录执行**（NeuBoot 要读 `./disk`）。

---

## 12. 变更记录

| 版本 | 变化 |
|---|---|
| 0.2.0-skeleton | CLI 骨架 + 四模块占位。`neu>` 提示符，8 条命令 |
| 0.3.0 | 提示符改 `$`，补 `login`/`protect`/`unprotect`（共 10 + 1 条）；<br>文件表改 **64 KB Disk Image + 链表** 并加每文件安全字段；<br>`run` 改真 **fork + execl**；<br>NeuBoot 改**从 `disk/` 文件夹装载**，S10 第 4 步改为显式调用 `security_set_boot_user()`；<br>`neuboot_init` 增加 `folder` 参数，新增 10 个函数（见各表）；<br>构建加 `-D_POSIX_C_SOURCE=200809L` |
| 0.3.0 之后的修订 | ① `run` 输出顺序：fork 后等 ~100 ms 收割秒退程序；② 新增 `disk/worker.c` 演示 `plist`/`stop`；<br>③ **新增 `security_set_boot_user()`**——S10「设置用户为 guest」由 NeuBoot 主动执行，<br>不再依赖 `security_init()` 的默认值；④ 测试 122 → 126 项 |
