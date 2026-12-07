# Review 1 答辩手册（详细版）：Student 4 · NeuBoot Bootloader

> **依据**：`NeuMiniOS Technical Reviews - Student Preparation Guide 2026–27`（官方）
> **你的代码**：`src/neuboot.c`（193 行）+ `include/neuboot.h`
> **本文用途**：明天答辩前 30 分钟翻一遍就能上场；每一条都对应到具体代码行。

---

## 目录

1. [明天这 10 分钟怎么过](#1-明天这-10-分钟怎么过)
2. [评分表拆解：每一分靠什么拿](#2-评分表拆解每一分靠什么拿)
3. [你的子系统一页纸](#3-你的子系统一页纸)
4. [代码地图：neuboot.c 每个函数](#4-代码地图neubootc-每个函数)
5. [题库八问：完整答案](#5-题库八问完整答案)
6. [高频追问 15 条](#6-高频追问-15-条)
7. [知识点清单：C 与 OS](#7-知识点清单c-与-os)
8. [集成讲解：一条命令穿过四个人](#8-集成讲解一条命令穿过四个人)
9. [现场演示脚本](#9-现场演示脚本)
10. [诚实清单：已知不足与下一步](#10-诚实清单已知不足与下一步)
11. [GenAI 使用怎么说](#11-genai-使用怎么说)
12. [英文口语卡片](#12-英文口语卡片)
13. [卡住时的三个话术](#13-卡住时的三个话术)
14. [会前 10 分钟 checklist](#14-会前-10-分钟-checklist)
15. [团队 10 分钟编排](#15-团队-10-分钟编排)
16. [术语中英对照](#16-术语中英对照)

---

## 1. 明天这 10 分钟怎么过

**这不是上台演讲。** 官方原话：

> "A technical review is NOT a presentation from the front of the classroom.
> It is a professional discussion with the tutor at your desk in the classroom
> with ALL members of the group present."

时间线（10 分钟，全组）：

| 时间 | 发生什么 | 你要做的 |
|---|---|---|
| 0:00–0:30 | 导师报组号，坐下，确认全员到齐 | 电脑已经开好、`./neuromini` 已能跑 |
| 0:30–1:00 | 导师问"谁负责哪部分" | 轮到你说：*"I did NeuBoot, the boot loader, in `src/neuboot.c`."* |
| 1:00–8:00 | 逐个同学提问（每人约 1.5–2 分钟） | 别人被问时**不要抢答**，可以补充一句 |
| 8:00–9:30 | 交叉/集成问题（"`run` 怎么从你的模块走到进程管理？"） | 这是你占优势的地方，按第 8 节讲 |
| 9:30–10:00 | 导师收尾、可能让谁再演示一下 | 准备好随时敲那 3 条命令 |

**四个必须记住的规则**

1. **全员必须到场**——缺席 = 这次评审 0 分。
2. **被问到时自己答**——不要推给队友，也不要替队友答他的题。
3. **可以看代码**——不是闭卷，导师就喜欢看你指着代码讲。
4. **诚实**——不确定就说 "I'm not sure, let me check"，然后翻代码；比编造强得多。

---

## 2. 评分表拆解：每一分靠什么拿

Meeting 1 占 Task 2 的 **40%**、课程总分 **20%**。三个评分项：

| 评分项 | 权重 | 具体看什么 | 你的准备动作 |
|---|---|---|---|
| **Technical Understanding** | 40% | 能解释子系统设计、你写的代码、涉及的 C 概念和 OS 原理 | 第 4、5、7 节（能指到行号） |
| **Progress & Individual Contribution** | 40% | 拿出**证据**说明"这是我做的、我测的" | 第 9、10 节（演示 + git 提交记录） |
| **Response to Questions** | 20% | 回答清晰准确，被追问能说理由 | 第 6 节（15 条追问） |

官方给的反面例子（必须避免）：

> ❌ "I worked on the boot loader." ← 太笼统
>
> ✅ "I wrote `neuboot_init()` and `load_folder()` in `src/neuboot.c`.
> `load_folder()` opens the host directory with `opendir`, filters with `stat`,
> reads each file into a malloc'd buffer and hands it to `fs_add()`, which copies
> it into the 64 KB Disk Image. I tested it with `make test`, which boots the
> system and asserts five files are loaded."

**你的"个人贡献"证据（现在就准备好）**

| 证据 | 怎么展示 |
|---|---|
| 代码是你负责的 | 打开 `src/neuboot.c`，指出 `neuboot_init` / `load_folder` / `neuboot_run` |
| 有测试覆盖 | `make test` → 里面 `test_boot_and_image()` 专测装载 |
| 有提交记录 | `git log --oneline --author=<你的名字> -- src/neuboot.c` |
| 能现场演示 | `./neuromini` 五步启动 + `run helloworld` |

---

## 3. 你的子系统一页纸

### 3.1 它是什么

> NeuBoot 是**第一个运行的组件**。它在任何命令能执行之前做四件事，
> 然后把控制权交回 `main()`，由 CLI 主循环接手。

### 3.2 它**不**做什么（边界，面谈常考）

| 不做 | 谁做 |
|---|---|
| 不执行命令 | `main.c` 的 CLI 循环 |
| 不管理进程 | `process.c`（`fork` + `exec`） |
| 不判断权限 | `security.c` 的 `security_check()` |
| 不自己存文件字节 | `file_system.c`（`fs_add` 复制进 Disk Image） |
| 不校验"镜像格式" | 不需要——执行的是真 Linux 可执行文件，能不能跑由 `exec` 决定 |

### 3.3 五步（作业 S10，顺序必须背）

```text
1  Create the Disk Image in memory         → fs_init()             （64 KB 一次 malloc）
2  Load every file from your folder        → load_folder()         （opendir/readdir/stat/fread）
3  Add each file to the file list          → fs_add()              （复制进 Disk Image + 挂链表）
4  Set the logged-in user to guest         → security_set_boot_user()
5  Start the CLI                           → 返回 main()，由它的 for(;;) 接手
```

### 3.4 一张图

```text
Linux 文件夹 disk/
  notes.txt        ┐
  hello.c          │  opendir / readdir
  helloworld(ELF)  ├──────────────► load_folder()
  worker   (ELF)   │                     │
  worker.c         ┘                     │ malloc(size+1) + fread
                                         ▼
                              fs_add(name, bytes, size, is_elf)
                                         │
                    ┌────────────────────┴────────────────────┐
                    ▼                                         ▼
         Disk Image（64 KB 一整块）                  文件链表 FileEntry
         每个文件占一段连续字节                         name / size / data 指针
                                               is_protected / owner / allowed[]
                                         │
                                         ▼
                        security_set_boot_user()  →  当前用户 = guest
                                         │
                                         ▼
                             返回 main() → 打印 $ → 等命令
```

---

## 4. 代码地图：`neuboot.c` 每个函数

> 面谈最可能说的一句是：**"Show me one function."**
> 首选讲 `load_folder()`，因为它的 C 概念最多（目录流、`stat`、动态内存、所有权转移）。

### 4.1 `neuboot_init(folder)` — L103–147

| 步骤 | 行 | 代码 | 讲什么 |
|---|---|---|---|
| 默认文件夹 | 105 | `folder[0] ? folder : "disk"` | 允许 `./neuromini /some/folder` |
| 第 1 步 | 111 | `fs_init()` | 分配 64 KB Disk Image；失败就返回，不继续 |
| 第 2、3 步 | 119 | `load_folder(source)` | 装载 + 建链表（函数本身不返回错误） |
| 第 3 步汇报 | 123 | `fs_count()` / `fs_used()` | **加分项**：打印文件数和 Disk Image 用量 |
| **第 4 步** | 134 | `security_set_boot_user()` | **真的执行设置**，不是打印 |
| 第 4 步失败 | 136–139 | `fs_shutdown(); return status;` | **回滚**：已分配的 Disk Image 要释放 |
| 第 5 步 | 144 | `printf("5. starting the CLI")` | 只是宣告；真正的循环在 `main.c` |

### 4.2 `load_folder(folder)` — L37–101（**重点讲这个**）

```c
dir = opendir(folder);                     // L42
if (dir == NULL) { warn; return NEU_OK; }  // L43-46  ← 注意：不中止启动
while ((entry = readdir(dir)) != NULL) {   // L48
    if ("." || "..") continue;             // L57-59
    snprintf(path, ..., "%s/%s", ...);     // L61
    if (stat(path,&info)!=0 || !S_ISREG)   // L63
        continue;                          //         ← 跳过子目录
    in = fopen(path, "rb");                // L67      ← 二进制模式
    buffer = malloc(info.st_size + 1);     // L72      ← 按精确大小分配
    got = fread(buffer, 1, size, in);      // L79
    fclose(in);                            // L80
    fs_add(name, buffer, got, is_elf);     // L82      ← 所有权转移
    free(buffer);                          // L83      ← 立刻释放临时缓冲
    ...
}
closedir(dir);                             // L99
```

逐行要能说的**C / OS 概念**：

| 行 | 概念 | 一句话 |
|---|---|---|
| L42 | `DIR *` 目录流 | 目录像一个可以逐个读的流，不是数组 |
| L43–46 | 错误降级 | 打不开文件夹**不 crash**，进系统后 `list` 是空的 |
| L48 | `struct dirent` | `d_name` 是文件名字符串 |
| L57 | `.` / `..` | 不跳过会遍历到自己 |
| L63 | `stat` + `S_ISREG` | 过滤掉子目录/设备文件，只装普通文件 |
| L67 | `"rb"` | 二进制模式，Windows 上才有区别，Linux 上等价但更明确 |
| L72 | `malloc(size + 1)` | `+1` 让 0 字节文件也能拿到可 free 的指针 |
| L79 | `fread` 返回值 | 实际读到多少就是多少（`got`），不假设等于 size |
| L82 | **所有权转移** | `fs_add` 内部复制进 Disk Image；NeuBoot 不持有 |
| L83 | `free` | 不释放就变成"同一文件的第二份内存" |

### 4.3 `looks_executable()` — L30–34

```c
return size >= 4 && data[0]==0x7f && data[1]=='E' && data[2]=='L' && data[3]=='F';
```

- 为什么不用扩展名：`helloworld` **没有扩展名**，但它是程序。
- 为什么读 4 字节就够：ELF 魔数（`\x7fELF`）是 Linux 可执行文件的固定开头。
- 先判 `size >= 4` 是防越界读。

### 4.4 `neuboot_run(filename)` — L161–193（集成强的部分）

```text
L172  security_check("run", filename)   ① 安全：文件存在吗？是程序吗？受保护吗？
L177  fs_read(filename, &image, &size)  ② 借出字节（不复制！）
L182  空文件检查
L186  process_create(name, image, size) ③ 进程管理：写 /tmp → chmod → fork → exec
L191  printf("[BOOT] Loaded ... as PID n.")
```

**这里能讲三个模块的边界**，是"integration"分的最好素材。

### 4.5 `neuboot_shutdown()` — L149–153

```c
puts("[BOOT] shutdown.");
fs_shutdown();
```

- 谁分配的谁释放：Disk Image 是第 1 步 `fs_init()` 分配的，所以由这里 `fs_shutdown()` 释放。
- `main()` 的退出顺序：`neuboot_shutdown()` → `process_shutdown()` → `security_shutdown()`
  （和启动顺序相反）。

---

## 5. 题库八问：完整答案

> 英文部分是**可以直接念**的；中文是你的理解；最后一栏是导师追问时指哪。

### Q1 · What is the purpose of NeuBoot in your system?

> "NeuBoot is the boot loader and the first component that runs.
> Before any command can work, the operating system needs two things: a disk to
> store files in, and files to put on that disk.
> So NeuBoot creates the Disk Image — a single 64 KB block of memory — then scans
> a folder on the Linux host and copies every file into that Disk Image, building
> the linked list of file entries. It then sets the login session to `guest` and
> returns control to the CLI loop.
> It deliberately does **not** execute commands, schedule processes or check
> permissions — those belong to the CLI, the process subsystem and the security
> subsystem."

**中文**：只准备运行环境，不干活。
**追问指哪**：`src/neuboot.c` 文件头注释 L1–16。

---

### Q2 · How are you reading files from the Linux host?

> "In `load_folder()` I use `opendir()` and `readdir()` to walk the folder.
> For each entry I skip `.` and `..`, and I call `stat()` and check
> `S_ISREG(st_mode)` so that only regular files are loaded — subdirectories are
> skipped.
> I build the full path with `snprintf`, open the file with `fopen(path, "rb")`,
> `malloc` a buffer of the exact size, and read it with a single `fread`.
> I take the size from `stat` rather than `fseek`/`ftell`, because the directory
> scan already gives me a `struct stat`, so it saves one pass over the file."

**中文**：`opendir/readdir` → `stat` 过滤 → `fopen("rb")` + `fread`；大小取自 `stat` 省一次读。
**代码**：L42–79。

**追问**："What if the folder doesn't exist?" →
> "I print a warning and keep booting with an empty file system. A wrong path in a
> demo should not crash the operating system."

---

### Q3 · How do you allocate sufficient memory for each file?

> "There are two allocations, and the ownership is different for each.
> **First**, a temporary read buffer in NeuBoot: `malloc(st_size + 1)`. I fill it
> with `fread`, pass it to `fs_add()`, and `free()` it immediately on the next
> line — NeuBoot never keeps file bytes.
> **Second**, the permanent copy: `fs_add()` calls `disk_alloc()`, which carves out
> `size` bytes inside the pre-allocated 64 KB Disk Image and returns a pointer into
> it; it also `malloc`s one linked-list node.
> So after boot, the file subsystem owns both the bytes and the node, and frees
> them in `fs_shutdown()`."

**中文**：两层——临时缓冲读完就 free；永久副本在 Disk Image 里，归文件系统所有。
**代码**：NeuBoot L72/L82/L83 → `fs_add()` L218 → `disk_alloc()` L114。

**追问**："Why not keep the buffer?" → *"That would be two copies of the same bytes."*

---

### Q4 · How will you populate the Disk Image?

> "`fs_add(name, data, size, executable)` does it:
> first it validates the name and rejects a duplicate; then `disk_alloc()` reserves
> space inside the Disk Image — compacting first if the free space is fragmented —
> and bumps the `disk_used` counter;
> then it `malloc`s a `FileEntry`, copies the bytes into the reserved space, records
> name, size, executable flag and the default security fields, and appends the node
> to the tail of the linked list.
> If the image is full it returns `NEU_ERR_FULL`; NeuBoot prints a warning for that
> one file and continues loading the rest."

**中文**：`disk_alloc` 切块 + 节点挂链表尾；满了 `FULL`，只跳过那个文件。
**代码**：`src/file_system.c` `fs_add()` L218。

---

### Q5 · How will you initialise the current user to guest?

> "The user session belongs to the security subsystem, so NeuBoot does not write its
> internals. The security module exposes a boot-only function,
> `security_set_boot_user()`, and step 4 of my boot sequence calls it — that is a
> real assignment, not just a print.
> The function takes **no arguments**, so it can only ever set the session to
> `guest`; it cannot be abused to become `root` without a password.
> I also check the return value: if it fails, I free the Disk Image and abort the
> boot instead of starting with an unknown user."

**中文**：接口由安全模块提供，但**第 4 步由引导器主动执行**且检查返回值；**不带参数**是为了防止免密提权。
**代码**：L134–141；`include/security.h` L38；测试里有反向验证（先 login root 再调，断言回到 guest）。

**追问**："Why not just rely on `security_init()`?" →
> "Because then step 4 would only *print* whatever the default happens to be. If the
> default ever changed, the boot would silently start as the wrong user."

---

### Q6 · How will control pass from NeuBoot to the CLI?

> "By a normal function return — no threads, no signals.
> `main()` calls `security_init()`, `process_init()`, `neuboot_init(folder)`, and
> then enters a `for (;;)` loop that prints the `$ ` prompt and reads a line with
> `fgets()`.
> `neuboot_init()` performs steps 1–4, prints step 5 as an announcement, and
> returns. On exit, `main()` calls `neuboot_shutdown()`, which frees the Disk Image."

**中文**：函数返回；引导器只"准备好"，CLI 负责"循环读命令"；退出时反向清理。
**代码**：`src/main.c` L117–133（初始化）、L156（主循环）。

---

### 早期 Q1 · What needs to be ready before NeuMiniOS displays its first prompt?

> "Four things, in this order:
> **one**, the security subsystem — the user table and the current session — because
> every later command is authorised against it;
> **two**, the process subsystem — an empty table with IDs starting from 1;
> **three**, the Disk Image created and populated, with the file linked list built;
> **four**, and only then does `main()` print `$ ` and start reading commands.
> If any of the first three fails, `main()` unwinds what it already started and exits
> instead of showing a broken prompt."

**中文**：安全表 → 进程表 → Disk Image + 链表 → 才显示 `$`；失败要**逐级回滚**。
**代码**：`main.c` L117–133。

---

### 早期 Q2 · Why do files need to be loaded from Linux into the Disk Image?

> "Three reasons.
> **First**, the Disk Image *is* the NeuMiniOS disk. If my commands read the host
> folder directly, then `list`, `view`, `copy`, `delete` would be operating on the
> Linux file system, not on an in-memory OS file system — and the linked-list design
> in the coursework would have nothing to store.
> **Second**, boot becomes a snapshot: after boot, the host folder can change and
> NeuMiniOS still sees a consistent file system.
> **Third**, `run` needs the program bytes in memory. It extracts them out to
> `/tmp`, sets execute permission and `exec`s them. Without the bytes in the Disk
> Image there would be nothing to extract."

**中文**：①Disk Image 才是这个 OS 的磁盘 ②开机即快照 ③`run` 要抽出字节去 exec。

---

## 6. 高频追问 15 条

| # | 导师可能问 | 你的答案（英文/中文混着说都行） |
|---|---|---|
| 1 | Why `stat` and not `ftell`? | 目录扫描已经给了 `struct stat`，省一次读；还能顺手拿权限位 |
| 2 | Why `"rb"` binary mode? | 明确二进制；文本模式下某些平台会转换换行 |
| 3 | What if two files have the same name? | `fs_add` 返回 `NEU_ERR_CONFLICT`，打印 warning，跳过那个 |
| 4 | What if the Disk Image is full? | `disk_alloc` 失败 → `NEU_ERR_FULL` → warning，其他文件照装 |
| 5 | Who frees the file bytes? | 文件系统：`fs_shutdown()` 释放 Disk Image；`fs_delete` 只释放节点，字节靠压实回收 |
| 6 | Why 64 KB? | `NEU_DISK_SIZE` 常量；够装演示文件，也能演示"磁盘满" |
| 7 | How do you know a file is a program? | 前 4 字节 ELF 魔数 `\x7fELF`；不看扩展名，因为 `helloworld` 没扩展名 |
| 8 | Why skip subdirectories? | 作业的目录层级是加分项，我们没做；`S_ISREG` 保证不会把目录当文件读 |
| 9 | What if a file is huge? | 单个文件超过剩余 Disk Image 会 `NEU_ERR_FULL`，warning 后跳过；不会崩 |
| 10 | Is the loaded copy deep or shallow? | **深拷贝**：`fs_add` 内部 `memcpy` 进 Disk Image；所以 NeuBoot 立刻 free 临时缓冲 |
| 11 | What happens on exit? | `neuboot_shutdown()` → `fs_shutdown()`；顺序和启动相反 |
| 12 | Where's the `run` logic? | `neuboot_run()`：`security_check` → `fs_read` → `process_create` |
| 13 | Why doesn't NeuBoot check permissions itself? | 它调 `security_check()`；规则本身属于安全模块 |
| 14 | What if `security_set_boot_user()` fails? | 打印错误、`fs_shutdown()` 回滚、返回错误码，启动中止 |
| 15 | Can I load a different folder? | `./neuromini /path/to/folder`；不传就是 `./disk` |

---

## 7. 知识点清单：C 与 OS

> 导师喜欢听"你知道自己在用什么"。每条一句定义 + 在你代码里哪一行。

| 概念 | 一句话 | 你的代码 |
|---|---|---|
| 目录流 `DIR *` | 用 `opendir` 打开、`readdir` 逐个读、`closedir` 关闭 | L42 / L48 / L99 |
| `struct dirent` | 一个目录项，`d_name` 是文件名 | L48 / L57 |
| `stat` / `S_ISREG` | 取文件元信息；判断是不是普通文件 | L63 |
| `fopen` / `fread` / `fclose` | 打开、按字节读、关闭 | L67 / L79 / L80 |
| 动态内存 | `malloc` 按需分配，`free` 归还；C 没有 GC | L72 / L83 |
| 所有权（ownership） | 谁分配谁释放；借出的指针不能 free | L82–83（转移给 `fs_add`） |
| 指针与数组 | 缓冲区用 `unsigned char *`；大小单独传，不靠 `'\0'` | L52 / L72 |
| 结构体 | `FileEntry` 是链表节点 + 元信息 + 安全字段 | `include/file_system.h` |
| 链表 | 每个节点 `next` 指向下一个；追加到尾部 | `fs_add()` |
| 系统调用 vs 库函数 | `fork/exec` 是内核接口；`printf/fopen` 是 C 库 | `process.c` |
| `fork()` | 复制出子进程；返回值区分父子 | `process_create()` |
| `exec*()` | 用新程序替换自身镜像；成功不返回 | `process_create()` 子分支 |
| `waitpid(WNOHANG)` | 非阻塞回收僵尸子进程 | `process.c` 轮询 |
| 进程 vs 程序 | 程序是文件；进程是它的运行实例（PID） | `plist` 的 ID/PID 两列 |
| 模块边界 | 每个子系统只暴露头文件里那几个函数 | 6 个头文件 |
| 错误码约定 | 模块返回 `int` 状态码，CLI 统一翻译成文字 | `neu_status_string()` |
| 逐级回滚 | 初始化失败时按相反顺序释放已启动的模块 | `main.c` L117–133 |

**被问"这个子系统用到哪些 OS 原理"时这样答**：

> "It is about how an operating system comes up: it needs a **file system** before
> it can run anything, so boot builds one from the host; it needs an **identity**
> before it can authorise anything, so boot sets a default session; and it needs to
> **hand over** to a command interpreter, which is a plain function return here.
> The files themselves are **copied into memory we own**, which is why the boot
> loader must be careful about ownership and releasing the temporary buffers."

---

## 8. 集成讲解：一条命令穿过四个人

这是导师最爱的"integration"题。**`run helloworld` 的完整链路**（能背就背）：

```text
① main.c（全组）
   fgets 读一行 → strtok 拆成 "run" / "helloworld" → 参数个数校验
        │
② neuboot.c（你）
   security_check("run", "helloworld")
        │   → 安全模块：文件存在？是程序？受保护吗？白名单里有你吗？
        │     失败就返回 NOT_FOUND / INVALID / PERMISSION，这里直接返回
        ▼
   fs_read("helloworld", &image, &size)
        │   → 文件模块：借出 Disk Image 里的指针（**不复制**）
        ▼
   process_create("helloworld", image, size, &pid)
        │   → 进程模块：
        │      1. 写 /tmp/neu_run_1
        │      2. chmod(0700)          ← 没有 x 位 exec 会 EACCES
        │      3. fflush(stdout)       ← 否则子进程会重复父进程缓冲区
        │      4. fork()
        │      5. 子进程 execl("/tmp/neu_run_1", ...)
        │      6. 父进程登记 ID 1 + Linux PID，轮询 waitpid 约 100 ms
        ▼
   printf("[BOOT] Loaded 'helloworld' as PID 1.")
        │
③ process.c（组员 1）→ 子进程打印 "Hello World"
④ 回到 main.c 的循环，打印下一个 "$ "
```

**你要强调的一句话**：

> "The bytes travel **by pointer** from the file system to the process subsystem —
> no copying between modules. The only copy is the one made at load time, when the
> file is stored in the Disk Image."

中文：**模块之间传指针，只有装载时复制一次。**

---

## 9. 现场演示脚本

**准备状态**：WSL 已进项目目录，`./neuromini` 能跑（**不要现场编译**）。

### 30 秒版（导师说 "show me" 时用）

```bash
./neuromini
```

```text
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

**边跑边说**（一句话一句）：

> "That's my five boot steps. Step 1 allocates the 64 KB Disk Image.
> Step 2 and 3 load each file — you can see the size and whether it was detected
> as a program or a data file. Step 4 is the guest session.
> Step 5 hands over to the CLI."

### 10 秒版（证明装载是真读取，不是写死）

```text
$ list
```

> "These are the files that came from `disk/` on the host — the sizes match the
> real files."

### 5 秒版（证明 run 链路通了）

```text
$ run helloworld
Hello World
[BOOT] Loaded 'helloworld' as PID 1.
```

> "That `Hello World` came from the child process that `process` forked and exec'd —
> not from a printf in my code."

### 备用（如果被问"换个文件夹呢"）

```bash
./neuromini /tmp/empty_dir     # list 为空，但系统照常启动
```

---

## 10. 诚实清单：已知不足与下一步

Meeting 1 的 **Progress & Individual Contribution 占 40%**，官方特别说：

> "If something is incomplete, explain what already works, where the difficulty
> lies and how you plan to resolve it. An honest plan is useful."

**你要主动说的三条局限**（说了反而是加分项）：

| 局限 | 为什么 | 怎么改进 |
|---|---|---|
| **不递归子目录** | `S_ISREG` 只装普通文件；目录层级是加分项，没做 | 把文件链表节点加 `parent`，支持 `cd` / `mkdir` |
| **Disk Image 固定 64 KB** | 简单、能演示"磁盘满" | 改成参数或动态增长 |
| **文件名不区分大小写/无路径** | 用 `d_name` 直接当名字 | 存完整相对路径，支持子目录 |

**再补一句"下一步"**（体现你还有计划）：

> "My next step for the second review is to support subdirectories, because
> directory hierarchy is one of the five extra-credit features, and to show the
> loaded path in the boot messages."

---

## 11. GenAI 使用怎么说

作业说明明确允许 AI 辅助，但要求**说明怎么用的**，并且**你必须能解释代码**。

**被问 "Did you use AI?" 时照这个说**：

> "Yes, I used AI tools as a helper — mainly to understand the coursework
> requirements, to review interface design and to check C and POSIX pitfalls.
> For example it helped me work out that `-std=c11` hides `fork` unless we define
> `_POSIX_C_SOURCE`, and that `usleep` is removed in POSIX 2008.
> But I ran everything myself: `make test` runs 126 checks, I traced the boot
> sequence in the debugger, and I can explain every line of `neuboot.c` —
> for instance why step 4 calls `security_set_boot_user()` with no arguments."

**要点**：
1. **主动承认**（被动被问出来更糟）；
2. **说清用途**（理解/检查/查坑，不是"它替我写完我就交了"）；
3. **马上给证据**（能解释、能跑测试、能指出具体设计取舍）。

---

## 12. 英文口语卡片

背这 12 句，够撑住 2 分钟：

1. "My part is NeuBoot — the boot loader — in `src/neuboot.c`."
2. "It is the first component that runs."
3. "It creates the Disk Image, loads the files, sets the session to guest, and hands over to the CLI."
4. "It does not execute commands or manage processes."
5. "I open the host folder with `opendir` and `readdir`."
6. "I filter with `stat` and `S_ISREG` so only regular files are loaded."
7. "I `malloc` a buffer of the exact file size and `fread` into it."
8. "Then I pass the buffer to `fs_add`, which copies it into the Disk Image — so I can free it immediately."
9. "The only permanent copy is the one inside the Disk Image."
10. "For `run`, the bytes travel by pointer: `fs_read` → `process_create`."
11. "If the boot user cannot be set, I free the Disk Image and abort the boot."
12. "The main limitation is that subdirectories are skipped; that is my next step."

**连接词**（卡壳时救命）：*"So..." / "The reason is..." / "For example..." / "In this case..."*

---

## 13. 卡住时的三个话术

1. **没听清** → *"Sorry, could you repeat the question?"*（完全允许，官方鼓励）
2. **不确定** → *"I'm not sure — can I check the code?"* 然后**真的翻代码**，指着说
3. **不知道** → *"I don't know that yet. What I do know is ..."*（转回你会的部分，**不要编**）

**绝对不要做的**：

- 编一个代码里没有的函数名（导师会当场让你打开代码）
- 说"这是我同事写的"（先说自己负责哪一块，再说明边界）
- 抢答队友的题

---

## 14. 会前 10 分钟 checklist

- [ ] WSL 里 `cd "/mnt/d/operation system/NeuMiniOS"`，`./neuromini` 能跑出五步
- [ ] `src/neuboot.c` 在编辑器打开，光标停在 `neuboot_init`（L103）
- [ ] 另一处定位到 `load_folder`（L37）
- [ ] `git log --oneline -5` 看一眼，能说出最近两个提交干了什么
- [ ] 五个数字背下来：**5 步 / 64 KB / 5 个进程 / 49 字符 / 4 字节 ELF**
- [ ] 第 12 节的 12 句英文读顺一遍（出声）
- [ ] 确认全组都在场、约好谁先开口
- [ ] 手机静音、水放桌边

---

## 15. 团队 10 分钟编排

**建议的开场（30 秒，全组轮流一句）**：

> 组员 1（进程）："I did process management — `src/process.c`."
> **你（NeuBoot）**："I did NeuBoot, the boot loader — `src/neuboot.c`."
> 组员 2（文件）："I did the file system — `src/file_system.c`."
> 组员 3（安全）："I did security — `src/security.c`."
> 任意一人："We built the CLI together in `src/main.c`."

**你的 2 分钟怎么分配**：

| 时间 | 内容 |
|---|---|
| 10 s | 一句话定位（第 12 节第 1–4 句） |
| 40 s | 五步 + 现场跑 `./neuromini` |
| 40 s | 解释 `load_folder()`（第 4.2 节那张表） |
| 20 s | `run` 的集成链路（第 8 节） |
| 10 s | 局限 + 下一步（第 10 节） |

**别人被问时**：不要插话；如果是**集成问题**涉及你的模块，可以补一句
*"On my side, `neuboot_run` just passes the pointer to `process_create`."*

---

## 16. 术语中英对照

| 中文 | 英文 | 在你的代码里 |
|---|---|---|
| 引导加载器 | boot loader | `neuboot_init` |
| 磁盘镜像 | Disk Image | `NEU_DISK_SIZE` 那一块内存 |
| 链表 | linked list | `FileEntry.next` |
| 节点 | node | `FileEntry` |
| 目录流 | directory stream | `DIR *` |
| 普通文件 | regular file | `S_ISREG` |
| 动态分配 | dynamic allocation | `malloc` / `free` |
| 所有权 | ownership | 临时缓冲 vs Disk Image |
| 借出指针 | borrowed pointer | `fs_read` / `fs_lookup` |
| 系统调用 | system call | `fork` / `exec` / `stat` |
| 子进程 | child process | `fork` 的返回值 0 分支 |
| 僵尸进程 | zombie process | 没 `waitpid` 就会留 |
| 可执行文件 | executable | ELF 魔数 |
| 权限位 | permission bits | `chmod 0700` |
| 会话/当前用户 | session / current user | `security_current_user()` |
| 白名单 | allow-list | `FileEntry.allowed[]` |
| 状态码 | status code | `NEU_ERR_*` |
| 回滚 | roll back / unwind | 初始化失败时反向释放 |

---

## 附：一页纸速记（打印出来带身上）

```text
我的模块：NeuBoot · src/neuboot.c（193 行）

五步（S10）：
 1 fs_init()              建 64 KB Disk Image
 2 load_folder()          扫 Linux 文件夹（opendir/readdir/stat）
 3 fs_add()               复制进 Disk Image + 挂链表
 4 security_set_boot_user() 设 guest（无参数、检查返回值）
 5 返回 main()            由 for(;;) 启动 CLI

装载循环（load_folder）：
 opendir → readdir → 跳过 . / .. → stat + S_ISREG 过滤
 → fopen("rb") → malloc(size+1) → fread → fs_add(复制) → free(临时)

run 链路（neuboot_run）：
 security_check("run") → fs_read(借指针) → process_create(fork+exec)

数字：5 步 / 64 KB / 5 进程 / 49 字符 / 4 字节 ELF
局限：不递归子目录、Disk Image 固定 64 KB

证据：make test = 126 项全过；./neuromini 五步启动；run helloworld → Hello World
```

**祝明天顺利。** 记住：导师要的是**你能讲清楚**，不是系统完美。
