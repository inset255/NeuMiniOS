# Review 1 准备：Student 4 · NeuBoot Bootloader

> 依据：`NeuMiniOS Technical Reviews - Student Preparation Guide 2026–27`（官方）
> 被问范围：你那张题库（6 条技术/集成 + 2 条 early-stage）
> 你的代码：`src/neuboot.c`（179 行）+ `include/neuboot.h`

---

## 一、先搞清楚这是什么样的会议

| 项 | 内容 |
|---|---|
| 形式 | **桌边问答**，不是上台演讲。导师走到你们桌边坐下问问题 |
| 时长 | 全组 **10 分钟**，平均每人 ~2 分钟 |
| 全员必须到 | 缺席 = 该次评审 0 分 |
| Meeting 1 权重 | 占 Task 2 的 **40%**，占课程总分 20% |
| 期望 | **不要求系统完成**，但要有真实进展和技术理解 |

**Meeting 1 的三个评分项（务必对上）**

| 评分项 | 权重 | 你必须做的 |
|---|---|---|
| Technical Understanding | 40% | 讲清子系统设计、代码、涉及的 C 概念和 OS 原理 |
| Progress + Individual Contribution | 40% | 拿出证据说明"这段是我写的、我测过" |
| Response to Questions | 20% | 直接、准确回答，被追问时能解释理由 |

> 官方原话："instead of saying 'I worked on file management', identify the function
> you implemented, explain its data structure and show a test of its behaviour."
> → **不能只说"我负责引导部分"，要能指着函数说。**

---

## 二、你的定位：一句话版本

> **"NeuBoot is the first thing that runs. It builds the in-memory file system
> from the host folder, sets the initial user to guest, and then hands control to
> the CLI. It does not run commands and it does not schedule processes."**

中文：NeuBoot 是系统启动时第一个跑的东西。它做三件事——**建 Disk Image、把 Linux
文件夹里的文件装进来、把当前用户设成 guest**，然后把控制权交给 CLI。
它**不执行命令、不调度进程**。

**五步（对应作业 S10，顺序要背下来）**

```text
1  create the Disk Image in memory          → fs_init()
2  load every file from a folder on Linux   → load_folder()
3  add each file to the file list           → fs_add()（链表 + Disk Image）
4  set the logged-in user to guest          → security_init() 已经设好
5  start the CLI                            → 返回 main()，由它的循环接手
```

代码位置：[src/neuboot.c:103](../src/neuboot.c#L103) `neuboot_init()` 里就是这五步，
每步一行 `printf`，所以演示时屏幕上能看到 1–5。

---

## 三、题库八问：可以照读的英文答案

### Q1. What is the purpose of NeuBoot in your system?

> "NeuBoot is the boot loader. It is the first component that runs.
> It does two jobs before anything else can work: it creates the Disk Image
> — a single 64 KB block of memory — and it copies every file from a folder on
> the Linux host into that Disk Image, building a linked list of file entries.
> Then it makes sure the current user is `guest`, and returns control to the CLI.
> It deliberately does not execute commands or manage processes; that is the CLI
> and the process subsystem."

**中文要点**：只在准备运行环境，不干活（不执行命令、不调度）。
**如果追问"为什么需要引导器？"** → 因为 NeuMiniOS 是跑在 Linux 上的"客户操作系统"，
它需要一个自己的文件系统，而这个文件系统是开机时从宿主文件夹快照出来的。

---

### Q2. How are you reading files from the Linux host?

> "In `load_folder()` I use `opendir()` and `readdir()` to walk the folder.
> For every entry I skip `.` and `..`, and I call `stat()` to skip anything that
> is not a regular file, so subdirectories are ignored.
> Then I open it in binary mode with `fopen(path, "rb")`, allocate a buffer of the
> exact size, and read it with `fread()`.
> I use `stat()` for the size rather than `fseek`/`ftell`, because the directory
> scan already gives me a `struct stat` — it saves one pass over the file."

**中文要点**：`opendir/readdir` 枚举 → `stat` 过滤目录 → `fopen("rb")` + `fread` 读进内存。
用 `stat` 拿大小而不是 `fseek/ftell`，因为目录扫描时已经拿到了 `struct stat`。

代码：[src/neuboot.c:37](../src/neuboot.c#L37) `load_folder()`

**可能追加**："What if the folder doesn't exist?"
> "I print a warning and continue booting with an empty file system. I chose that on
> purpose: a wrong path in a demo should not crash the operating system — the CLI
> still starts and `list` just shows nothing."

---

### Q3. How do you allocate sufficient memory for each file?

> "There are two levels.
> A **temporary buffer** in NeuBoot: `malloc(size + 1)` with the exact size from
> `stat()`, read the bytes in, then hand the buffer to `fs_add()` and
> **free it immediately** — NeuBoot does not keep it.
> The **permanent copy** lives inside the Disk Image: `fs_add()` calls
> `disk_alloc()`, which reserves `size` bytes inside the pre-allocated 64 KB block
> and returns a pointer into it. It also `malloc`s one linked-list node.
> So after boot, the ownership is: the file subsystem owns the bytes and the node,
> and frees them in `fs_shutdown()`."

**中文要点**：两层——临时缓冲（读完就 free）+ Disk Image 里的永久副本（文件系统拥有）。
这正是"所有权转移"的考点。

代码：[src/neuboot.c:72](../src/neuboot.c#L72)（malloc/fread）→
[src/file_system.c:218](../src/file_system.c#L218) `fs_add()` →
[src/file_system.c:114](../src/file_system.c#L114) `disk_alloc()`

**可能追加**："Why not keep the buffer you read?"
> "It would double the memory: the bytes would exist in the temporary buffer and in
> the Disk Image. The whole point of the Disk Image is that it is the single copy."

---

### Q4. How will you populate the Disk Image?

> "`fs_add(name, data, size, executable)`:
> first it rejects an invalid or duplicate name; then `disk_alloc()` reserves space
> inside the Disk Image and bumps the `disk_used` counter, compacting first if the
> free space is fragmented; then it `malloc`s a `FileEntry` node, copies the bytes
> into the reserved space, records name, size, executable flag and default security
> fields, and appends the node to the tail of the linked list.
> If the image is full it returns `NEU_ERR_FULL`, and the boot loader prints a
> warning for that file and keeps going."

**中文要点**：`disk_alloc` 在 64 KB 里切一块 + `FileEntry` 节点挂到链表尾；
满了返回 `FULL`，引导器打印警告但继续。

代码：[src/file_system.c:218](../src/file_system.c#L218)

**可能追加**："What happens after many deletes?"
> "Deleted bytes are not immediately reclaimed; they are left as holes and a later
> `fs_add` triggers `fs_compact()`, which moves the live files together. Without
> that, repeated copy/delete would exhaust the 64 KB even though `list` looks small."

---

### Q5. How will you initialise the current user to guest?

> "The user table and the 'who is logged in' state belong to the security subsystem,
> so NeuBoot does not touch its internals directly. Instead the security module
> exposes a boot-only function, `security_set_boot_user()`, and step 4 of my boot
> sequence **calls it** — it is a real assignment, not just a print.
> The function takes **no arguments**, so it can only ever set the session to
> `guest`; it cannot be used to become `root` without a password.
> That was a deliberate design decision: an earlier version relied on
> `security_init()` happening to default to `guest`, which meant that if the
> default ever changed, step 4 would silently start the system as the wrong user.
> I also check the return value: if it fails, I free the Disk Image and boot fails
> instead of starting with an unknown user."

**中文要点（面试可以这样说）**：

- 接口由安全模块提供，但**第 4 步由引导器主动执行**，返回值也检查；
- 关键是**不带参数**：`security_set_user("guest")` 那种写法会让任何人传 `"root"` 就免密提权，
  所以这个接口固定只能设成 guest；
- 为什么要显式调用：**不能依赖 `security_init()` 的默认值**——默认值一改，第 4 步就静默失效。

代码：[include/security.h](../include/security.h) `security_set_boot_user()`；
[src/security.c](../src/security.c) 实现；[src/neuboot.c](../src/neuboot.c) 第 4 步调用并检查返回值。
测试：`make test` 里有一段"先 login root，再调引导接口，断言回到 guest"，
证明它真的执行了设置动作，而不是碰巧默认就是 guest。

---

### Q6. How will control pass from NeuBoot to the CLI?

> "By a normal function return. NeuBoot does not own the loop and does not start a
> thread. `main()` does: `security_init()`, `process_init()`, `neuboot_init(folder)`,
> and then enters `for (;;)` printing `$ ` and reading a line with `fgets()`.
> `neuboot_init()` does steps 1–4, prints step 5 ('starting the CLI'), and returns.
> On exit, `main()` calls `neuboot_shutdown()`, which frees the Disk Image through
> `fs_shutdown()`."

**中文要点**：没有线程、没有信号，就是函数返回。引导器负责"准备好"，CLI 负责"循环读命令"。
退出时反向清理（`neuboot_shutdown → fs_shutdown`）。

代码：[src/main.c:117](../src/main.c#L117) `initialise_subsystems()`；
[src/main.c:156](../src/main.c#L156) 主循环；[src/neuboot.c:135](../src/neuboot.c#L135) 关闭。

---

### Early-stage 1. What needs to be ready before NeuMiniOS displays its first prompt?

> "Four things, in this order:
> **1** the security subsystem — user table and the current user `guest`, because
> every later command is authorised against it;
> **2** the process subsystem — an empty table with IDs starting at 1;
> **3** the Disk Image plus the file linked list — created and populated by
> `fs_init()` and `load_folder()`;
> **4** then `main()` prints `$ ` and the CLI starts reading commands.
> If any of the first three fails, `main()` unwinds what was already started and
> exits instead of showing a broken prompt."

**中文要点**：安全表 → 进程表 → Disk Image + 文件链表 → 才显示 `$`。
失败要**逐级回滚**（主程序的初始化函数就是这么写的）。

---

### Early-stage 2. Why do files need to be loaded from Linux into the Disk Image?

> "Because NeuMiniOS is a guest operating system running on top of Linux, and the
> Disk Image is its own disk. If my commands read the host folder directly, then
> `list`, `view`, `copy`, `rename`, `delete` would be operating on the Linux file
> system — not on an in-memory OS file system — and the linked-list design in the
> coursework would have nothing to store.
> Loading into the Disk Image also makes boot a snapshot: after boot the host folder
> can change and NeuMiniOS still sees a consistent file system.
> And `run` needs the program bytes in memory: it extracts them out to `/tmp`,
> sets execute permission and `exec`s them. Without the bytes in the Disk Image
> there is nothing to extract."

**中文要点**：三个理由——(a) Disk Image 才是这个 OS 的"磁盘"；
(b) 开机即快照，宿主机变了不影响；(c) `run` 要把字节从 Disk Image 抽出来执行。

---

## 四、如果导师说 "Show me one function"

选 **`load_folder()`**（[src/neuboot.c:37](../src/neuboot.c#L37)），按这个顺序讲：

| 行 | 代码 | 你要说的 C / OS 概念 |
|---|---|---|
| 42 | `dir = opendir(folder)` | 目录是一个流；失败返回 `NULL`，我打印警告而不是中止 |
| 48 | `while ((entry = readdir(dir)) != NULL)` | 遍历目录项，`struct dirent` 里有 `d_name` |
| 57 | `strcmp(entry->d_name, ".") …` | 必须跳过 `.` 和 `..`，否则会递归自己 |
| 63 | `stat(path, &info)` / `S_ISREG(info.st_mode)` | 用 `stat` 判断是不是普通文件，跳过子目录 |
| 72 | `buffer = malloc(info.st_size + 1)` | 按文件精确大小分配；`+1` 让 0 字节文件也可读 |
| 79 | `fread(buffer, 1, size, in)` | 二进制模式读，不能用 `strlen` 之类的字符串函数 |
| 82 | `fs_add(..., looks_executable(buffer, got))` | **所有权转移**：`fs_add` 复制到 Disk Image |
| 83 | `free(buffer)` | 临时缓冲用完立刻释放，避免双份内存 |
| 30 | `looks_executable()`：前 4 字节 `0x7f 'E' 'L' 'F'` | 不看扩展名，因为 `helloworld` 没有后缀 |

**一句话收尾**：
> "The important part is the ownership: NeuBoot reads temporarily and the file
> subsystem takes the permanent copy, so there is never more than one copy of a
> file's bytes in memory."

---

## 五、现场演示（准备 30 秒，别花太久）

```bash
cd "/mnt/d/operation system/NeuMiniOS"
make
./neuromini
```

屏幕上必须能看到：

```text
[BOOT] 1. creating the Disk Image in memory (65536 bytes)
[BOOT] 2. loading files from 'disk'
[BOOT]    loaded hello.c             528 bytes  data
[BOOT]    loaded helloworld        17360 bytes  program
[BOOT] 3. file list built: 5 file(s), 38524 of 65536 bytes used
[BOOT] 4. logged in as guest
[BOOT] 5. starting the CLI
$
```

然后一条命令证明整条链通了：

```text
$ run helloworld
Hello World
[BOOT] Loaded 'helloworld' as PID 1.
```

> 这句 `Hello World` 是**子进程真的执行出来的**，不是打印的字符串 —— 这是
> "我的子系统和其他子系统接上了"的最强证据。

如果被问"文件夹路径能换吗"：

```bash
./neuromini /tmp/somefolder
```

---

## 六、可能的追问（提前想好）

| 导师可能问 | 你怎么答（一句话） |
|---|---|
| Why `stat` and not `ftell`? | 目录扫描已经给了 `struct stat`，省一次读；而且能顺手拿到权限位 |
| What if two files have the same name? | `fs_add` 返回 `NEU_ERR_CONFLICT`，引导器打印 warning 并跳过 |
| Where is the 64 KB defined? | `NEU_DISK_SIZE` in `include/neu_common.h`，`fs_init()` 里一次 `malloc` |
| What if the Disk Image is full? | `disk_alloc` 失败 → `NEU_ERR_FULL` → warning，其他文件照装 |
| Who frees the file bytes? | `fs_shutdown()`；`fs_delete` 只释放节点，字节靠压实回收 |
| How do you know a file is a program? | 前 4 字节是 ELF magic；不看扩展名，`helloworld` 没有扩展名 |
| What's not finished? | ① 不递归子目录 ② 没有命令历史 ③ 没有持久化（作业不要求） |
| How did you use AI? | 诚实说明：用 AI 辅助理清接口和查坑，代码自己跑过测试并逐行能解释 |

---

## 七、必须背下来的数字

| 数字 | 含义 |
|---|---|
| **5** | 启动步骤（S10） |
| **64 KB / 65536 bytes** | Disk Image 大小 |
| **5** | 最多同时运行的进程 |
| **49** | 文件名字符上限（缓冲 50） |
| **4 字节** | ELF magic 长度（判定"是不是程序"） |

---

## 八、你的 2 分钟怎么用（英文开场，背下来）

```text
"My part is NeuBoot, the boot loader. It is in src/neuboot.c.

When the system starts, NeuBoot does four things and then hands over:
it creates the Disk Image, which is a single 64 KB block of memory;
it scans the folder 'disk' on the Linux host and copies every file into that
Disk Image, building the linked list of file entries;
it confirms the current user is guest; and then it returns to main, which
starts the CLI loop.

So if you run ./neuromini you can see the five boot steps printed.
And 'run helloworld' works because the program's bytes came out of the Disk
Image into /tmp, and the process subsystem forked and exec'd it."
```

（约 50 秒，剩下时间留给导师提问。）

---

## 九、别踩的坑

1. **不要说"我负责引导那一部分"就完事** —— 必须立刻跟一句"具体是 `src/neuboot.c`
   里的 `neuboot_init()` 和 `load_folder()`"。
2. **不要替队友回答他们的问题** —— 队友被问时你可以补充，但不要抢答（官方明确写了）。
3. **不要说"系统都做完了"** —— Meeting 1 是期中的，说清楚"核心链路通了，还差 X"更可信。
4. **诚实**：如果某处是 AI 帮你理清的，就说用了、并且你能解释每一行。
5. **准备好 Linux 环境**：提前 `wsl` 进项目、`make` 好、`./neuromini` 能跑，别现场编译。

---

## 十、会前 5 分钟清单

- [ ] WSL 已进入项目目录，`./neuromini` 能跑出五步启动
- [ ] `src/neuboot.c` 在编辑器里打开，定位到 `neuboot_init` / `load_folder`
- [ ] 五个数字背下来（5、64 KB、5、49、4 字节）
- [ ] 第 8 节开场英文读顺
- [ ] 队友都知道你负责 NeuBoot，不会重复介绍
- [ ] 全组都在场（缺席 = 0 分）
