# NeuMiniOS 四个子系统讲解

这份文档面向**接手这个项目的人**，以及**要答辩的组员**。它回答两个问题：

1. 这四个模块各自在做什么，为什么这么写？
2. 老师追问的时候，怎么解释自己的设计选择？

配套文档：

- 从零开始装环境、把项目跑起来 → [TUTORIAL.md](TUTORIAL.md)
- 环境搭建速查与排错 → [SETUP.md](SETUP.md)
- 本轮改了什么、验证到什么程度 → [HANDOFF.md](../HANDOFF.md)
- 接口合同（状态码、所有权、权限、镜像格式） → [INTERFACES.md](INTERFACES.md)

---

## 0. 全景：一条命令的旅程

`src/main.c` 里的 `for (;;)` 循环**只干三件事**：读一行、拆词、分发。它不碰文件表、
不碰进程链表，也**不判断权限**。

```text
neu> run demo.bin
  │
  ├─ main.c     读整行 → 去 \r\n → strtok 拆成 run / demo.bin → 参数个数校验
  │
  ├─ security   这个用户能不能 run 这个文件？           → NEU_ERR_PERMISSION
  ├─ file_sys   把 demo.bin 的字节给我（不复制，借给你）  → NEU_ERR_NOT_FOUND
  ├─ neu_image  这堆字节真的是合法镜像吗？              → NEU_ERR_INVALID
  ├─ process    造 PCB、复制镜像、分配 PID、进链表      → NEU_ERR_FULL / NOMEM
  │
  └─ main.c     输出 "[BOOT] Loaded 'demo.bin' as PID 1."
```

任何一个模块返回负数，CLI 统一补一行 `Error: run failed: <状态文本>.`。
**模块自己不拼错误文本**，只返回 `int`。

### 四条贯穿全局的设计原则

| 原则 | 意思 | 为什么 |
|---|---|---|
| **统一状态码** | 模块只返回 `NEU_OK` / `NEU_ERR_*`，文字由 `neu_status_string()` 翻译 | 四个人并行开发时不用争论"错误怎么打印"；以后换 GUI 前端也不用改模块 |
| **借用 vs 拥有** | 谁的 `malloc` 谁 `free`；借出的指针必须在注释里写清有效期 | C 没有 GC，这条写不清楚一定出内存 bug |
| **失败路径自己清场** | 每个函数在返回错误前，把自己这次分配的东西释放掉 | C 没有异常和 `finally` |
| **表驱动** | 权限、操作映射、演示数据都写成静态表 | 需求变了改数据，不改逻辑 |

---

## 1. File Management —— 最像"操作系统"的一块

### 1.1 数据结构：一个数组就是一块磁盘

[src/file_system.c:15](../src/file_system.c#L15)：

```c
typedef struct FileEntry {
    int in_use;                    // 槽位是否被占用
    char name[NEU_MAX_NAME_LEN];   // 名字直接内嵌，不是 char*
    unsigned char *data;           // 文件内容：自己 malloc 的一块
    size_t size;                   // 精确字节数，不做 NUL 结尾
} FileEntry;

static FileEntry files[NEU_MAX_FILES];   // 10 个槽位 = 一块"磁盘"
```

三个刻意的选择，每个都有理由：

**① 名字内嵌数组，不用 `char *name`**
用指针就得多一次 `malloc`，复制文件时名字也要单独分配，多一处可能失败的地方。
内嵌数组让 `FileEntry` 是自包含的，`memset` / `memcpy` 都省事。

**② `size` 精确，不补 `'\0'`**
如果按字符串的写法多分配一个字节补 `\0`，二进制镜像就可能被破坏——镜像里第 127
个字节可能正好是 `0x00`。所以"文件 = 字节串 + 长度"，能不能当文本看是**显示时**
才判断的。

**③ `NEU_MAX_FILES` 固定 10 个**
课设不需要动态扩容。固定数组让"满了"变成一条明确的失败路径（`NEU_ERR_FULL`），
而不是隐藏的崩溃。

### 1.2 唯一的"入库通道"：`store_file()`

[src/file_system.c:96](../src/file_system.c#L96) 是所有"产生新文件"操作的必经之路
（`fs_copy` 走它，`fs_init` 造演示文件也走它）：

```c
static int store_file(const char *name, const void *data, size_t size)
{
    if (!valid_name(name) || (data == NULL && size > 0)) return NEU_ERR_INVALID;
    if (find_file(name) != NULL)                        return NEU_ERR_CONFLICT;  // ① 重名
    slot = free_slot();
    if (slot == NULL)                                  return NEU_ERR_FULL;      // ② 满了
    if (size > 0) {
        copy = malloc(size);
        if (copy == NULL)                              return NEU_ERR_NOMEM;     // ③ 内存不够
        memcpy(copy, data, size);
    }
    /* 到这里才开始改全局状态 */
}
```

注意顺序：**三个可能失败的检查全部在 `malloc` 之前或紧跟其后**，任何一个失败时
全局状态（`files[]`）还没被碰过。这就是"失败路径不用回滚"的写法——
把会产生副作用的那一步放到最后。

### 1.3 名字校验：为什么是"拒绝"而不是"截断"

[src/file_system.c:39](../src/file_system.c#L39)：

```c
length = strlen(name);
return length > 0 && length < NEU_MAX_NAME_LEN;   // 1..49
```

如果写成"太长了就截断到 49 个字符"，会出现这种事：

```text
neu> copy a.txt aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa1
neu> copy a.txt aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa2
```

两个不同的名字截断后变成同一个 → 第二次悄悄覆盖第一次，或者莫名报"冲突"。
**用户输入的非法数据要在边界上拒绝，不要替用户猜。**

### 1.4 `fs_read()`：它借给你，不是给你

[src/file_system.c:484](../src/file_system.c#L484) 是全项目最好的"所有权教学案例"：

```c
int fs_read(const char *name, const void **data, size_t *size);
```

- 成功时 `*data` 指向文件系统内部那块 `malloc` 出来的内存；
- **调用者绝对不能 `free()`**，因为文件系统还要用它；
- 而且这个指针**随时可能失效**：删掉文件、复制导致重新分配、`fs_shutdown()`。

所以 [INTERFACES.md](INTERFACES.md) 第 2 节写死了一条：**要长期保存就自己复制**。
唯一的生产调用方是 NeuBoot，它拿到指针后立刻交给进程管理去复制，中间不做任何
可能改动文件系统的操作——所以不存在失效窗口。

### 1.5 三个附加细节

**`fs_copy` 是真深拷贝**：`store_file()` 会 `malloc` 新缓冲区再 `memcpy`，
所以两个文件各有一份内存。测试里用 `CHECK(data != copy_data)` 证明这一点。

**`fs_view` 自动判断文本还是二进制**：`is_text()` 扫描每个字节，全是可打印 ASCII
或 `\t\n\r` 就当文本原样输出，否则打印十六进制 + ASCII 对照。所以
`view notes.txt` 可读，`view demo.bin` 是干净的 dump 而不是一屏乱码。

**7 个演示文件不是装饰**：`seed_demo_files()`（[src/file_system.c:217](../src/file_system.c#L217)）
造出来的每个文件都对应一条失败路径，答辩时随手就能演示：

| 文件 | 演示什么 |
|---|---|
| `notes.txt` / `todo.txt` | 正常：view / copy / rename / delete |
| `demo.bin` | 正常：run 成功 |
| `empty.bin` | 失败：镜像为空 |
| `bad.bin` | 失败：magic 不对 |
| `trunc.bin` | 失败：截断 |
| `sys.bin` | 失败：权限拒绝 |

---

## 2. Security —— 为什么权限检查不在 CLI 里

### 2.1 位置问题：这是最容易答错的地方

"在 CLI 里统一判断权限"的写法看起来能用：

```c
/* 错误示范 */
} else if (strcmp(tokens[0], "delete") == 0) {
    if (!can_delete(current_user)) { puts("permission denied"); continue; }
    fs_delete(tokens[1]);
}
```

但它**不可靠**：只要以后多一个调用方（内部 API、脚本、第二个前端），
权限就被绕过了。真正的边界在 `fs_delete()` 这个"操作本身"上。

所以现在每个操作模块在自己的入口调 `security_check()`：

| 操作 | 谁在检查 | 需要什么权限 |
|---|---|---|
| `list` | `fs_list()` | read |
| `view` | `fs_view()` | read |
| `delete` | `fs_delete()` | write |
| `rename` | `fs_rename()`（旧名、新名都查） | write |
| `copy` | `fs_copy()`：读源用 `view`，建目标用 `copy` | read + write |
| `run` | `neuboot_run()` | exec |
| `plist` | `process_list()` | read |
| `stop` | `process_stop()` | exec |

答辩话术：**"CLI 只负责路由，不负责授权；授权发生在真正执行操作的地方，
这样换前端也不会漏。"**

### 2.2 模型本身：位标志 + 两张表

[src/security.c:34](../src/security.c#L34) 起是两张静态表，这就是全部策略：

```c
static const SecurityUser users[] = {
    {"student", SEC_READ | SEC_WRITE | SEC_EXEC},          // 默认
    {"guest",   SEC_READ},                                 // 只读
    {"admin",   SEC_READ | SEC_WRITE | SEC_EXEC | SEC_ADMIN},
};

static const SecurityRule rules[] = {
    {"list", SEC_READ}, {"view", SEC_READ}, {"plist", SEC_READ},
    {"copy", SEC_WRITE}, {"delete", SEC_WRITE}, {"rename", SEC_WRITE},
    {"run", SEC_EXEC},  {"stop", SEC_EXEC},
};
```

`security_check()`（[src/security.c:135](../src/security.c#L135)）就三步：

1. 操作名在不在表里？不在 → `NEU_ERR_INVALID`
   （**未知操作不是"放行"，是"非法"**，这是安全模块的基本态度）
2. 用户有没有这个权限位？没有 → `NEU_ERR_PERMISSION`
3. 如果是 write 类操作，资源是不是受保护的？是且不是 admin → `NEU_ERR_PERMISSION`

加一个角色或一个操作，只改表，逻辑一行都不用动。

### 2.3 受保护资源：读可以，改不行

```c
static const char *const protected_resources[] = { "sys.bin", "kernel.bin" };
```

保护条件是 `(rule->required & SEC_WRITE) != 0`，意思是**只拦"改名/删除/写入"**，
`view` 和 `run` 照旧。这就是"只读文件"的语义：

```text
neu> view sys.bin              → 可以看
neu> delete sys.bin            → permission denied
neu> copy notes.txt sys.bin    → permission denied（目标是受保护文件）
neu> copy sys.bin backup.bin   → 允许（只是在读它）
```

`copy` 那条值得单独讲：`fs_copy()` 先 `security_check("view", source)` 确认能读源，
再 `security_check("copy", destination)` 确认能建目标。一个函数、两个资源、
两次检查——这就是"资源"参数为什么要单独传。

### 2.4 用户从哪来：一个诚实的简化

课程只给了 8 个必需命令，没有 `login`。所以这里没有擅自加第 9 个业务命令，
而是从环境变量 `NEUMINIOS_USER` 读，读不到就用 `student`：

```powershell
$env:NEUMINIOS_USER = "guest"; .\neuromini.exe   # 只读模式
$env:NEUMINIOS_USER = "admin"; .\neuromini.exe   # 可以删 sys.bin
```

```bash
NEUMINIOS_USER=guest ./neuromini
NEUMINIOS_USER=admin ./neuromini
```

这样能演示三条权限路径，同时**没有污染 CLI 的命令表**。如果老师要求真正的登录，
改 `security_init()` 和用户表即可，接口签名不用动——这就是"留接缝"。

---

## 3. NeuBoot —— 装载、校验、交接

### 3.1 它只做四件事

[src/neuboot.c:34](../src/neuboot.c#L34) 的 `neuboot_run()`，从头到尾不到 80 行：

```text
① 参数检查        文件名非空、长度 < 50（超长直接拒绝，不传给下游）
② 授权            security_check("run", filename)
③ 取镜像          fs_read()            ← 借用指针，不复制
④ 校验            neu_image_validate()
⑤ 交接            process_create()     ← 这里才复制
⑥ 输出            [BOOT] Loaded 'xxx' as PID n.
```

关键边界（答辩要说）：**NeuBoot 不遍历文件表、不实现调度、不执行镜像。**
它就是"门卫 + 检查员 + 搬运工"。

### 3.2 为什么要单独抽一个 `neu_image.c`

这是本轮唯一新增的接口文件。原因：**"镜像长什么样"这个知识需要出现在两个地方**——

- `fs_init()` 要造一个合法的 `demo.bin`；
- `neuboot.c` 要校验它。

写两遍就一定会改一处忘一处。更关键的是：[HANDOFF.md](../HANDOFF.md) 里明确记着
"课程材料没有规定镜像格式，要问老师"。**老师一旦给出正式格式，改一个文件就全局生效。**

### 3.3 格式本身：每个字段都能被问"为什么要有它"

头部固定 24 字节，小端序（详见 [INTERFACES.md](INTERFACES.md) 第 5.1 节）：

| 偏移 | 字段 | 为什么存在 |
|---|---|---|
| 0 | `'N''E''U''B'` magic | 一眼判断"这根本不是镜像"（比如把 `notes.txt` 拿去 run） |
| 4 | version = 1 | 格式升级时能明确报"版本不支持"，而不是当成损坏 |
| 6 | header size = 24 | 允许将来加字段而不破坏老镜像 |
| 8 | entry point | 真正的 boot loader 要"跳到哪开始执行"；这里是模拟，但语义要在 |
| 12 | payload size | **检测截断**：文件被切断时长度对不上 |
| 16 | checksum（FNV-1a 32） | **检测损坏**：字节被改了但长度没变 |
| 20 | flags = 0 | 预留；非 0 就明确拒绝，不装作支持 |

`payload size` 和 `checksum` 是两个不同的问题：一个抓"少了几个字节"，
一个抓"字节被改了"。只做其中一个都不够。

### 3.4 校验顺序不是随便排的

[src/neu_image.c:66](../src/neu_image.c#L66)：

```c
size == 0                          → "image is empty"
size < 24                          → "shorter than the 24-byte header"   ← 必须先查长度
magic                              → "bad magic"
version                            → "unsupported format version"
header size / flags / entry        → ...
payload_size > 4 MiB               → 防溢出
size - 24 != payload_size          → "truncated or trailing data"
payload_size == 0                  → "payload is empty"
checksum                           → "corrupt image"
```

两个关键点：

**① 先查长度再读字段。** 如果文件只有 10 个字节，还去读 offset 12 的 4 字节，
就是越界读——在真实系统里是段错误。所以"长度够不够"必须是第一道闸门。

**② 先查 magic 再查 version。** "这压根不是我们的镜像"比"版本不对"更常见、更准确。
反过来先查版本，用户会看到"版本不支持"而不是"这不是镜像"。

### 3.5 错误报告的两层设计

校验失败时你会看到**两行**：

```text
[BOOT] Rejected 'bad.bin': bad magic (not a NeuMiniOS image).   ← 给人看的：具体原因
Error: run failed: invalid argument.                            ← 给程序看的：统一状态码
```

`neu_image_validate()` 内部不打印任何东西：通过 `const char **reason` 把"人话原因"
带出来，把 `int` 状态码返回去。**模块只返回数据，打印是调用方的决定**——
这样同一个校验函数既能给 CLI 用，也能给将来的图形界面用。

### 3.6 镜像到底复制了几次？

**一次**，而且是在 `process_create()` 里。NeuBoot 拿的是借用指针，直接传下去，
进程模块自己 `malloc + memcpy`。

为什么不在这里再复制一次？那样就变成"NeuBoot 复制一次 → 进程模块再复制一次"，
纯浪费。所有权合同写清楚了：`fs_read()` 借出 → NeuBoot 不持有 →
`process_create()` 里复制一次收工。

---

## 4. Process Management —— 生命周期管理

### 4.1 PCB

[src/process.c:14](../src/process.c#L14)：

```c
struct NeuProcess {
    int pid;                    // 单调递增，不复用
    char name[NEU_MAX_NAME_LEN];// 名字内嵌，和文件表一致
    ProcessState state;         // READY → STOPPED
    unsigned char *image;       // 自己的一份镜像副本
    size_t image_size;
    struct NeuProcess *next;    // 单链表
};
```

**为什么进程要自己保存一份镜像？**
因为 `run demo.bin` 之后，用户完全可以 `delete demo.bin`。如果 PCB 里存的是文件名
或借用指针，那个进程立刻就废了。测试里专门验了这条：
创建进程 → 删掉文件 → 进程依然完整。

**为什么 PID 单调递增不复用？** 经典问题：

```text
进程 1 结束 → 新进程又拿 1 号 → 用户执行 "stop 1"，停掉的是新进程
```

不复用就不会有这种"用旧号干预新进程"的事故。

**为什么追加到链表尾部？** `plist` 按创建顺序显示，演示时"PID 1、2、3 依次出现"
比倒序直观。代价是每次插入要走到尾（最多 16 个节点，无所谓）。

### 4.2 `process_create()` 的三个失败点

[src/process.c:165](../src/process.c#L165)，注意资源获取的**嵌套顺序**和失败时的
**逆序释放**：

```c
if (process_count >= NEU_MAX_PROCESSES) return NEU_ERR_FULL;   // ① 满了

process = calloc(...);                     // 申请 1：PCB
if (process == NULL) return NEU_ERR_NOMEM; // ② PCB 没申请到

image_copy = malloc(image_size);           // 申请 2：镜像
if (image_copy == NULL) {
    free(process);                         // ← 申请 2 失败，退掉申请 1
    return NEU_ERR_NOMEM;                  // ③ 镜像没申请到
}
```

这就是 C 里没有 `try/finally` 时的标准写法：**申请是嵌套的，失败按相反顺序退回去**。
漏掉那个 `free(process)`，每次内存不足就泄漏一个 PCB——偏偏就是内存不足的时候。

还有一条接口合同：**失败时不写 `*out_pid`**，绝不返回未初始化的值。
测试里先把 `pid` 设成 `-1`，走完所有失败路径后再检查它没被改成垃圾。

### 4.3 `process_stop()`：幂等比报错友好

[src/process.c:133](../src/process.c#L133)：

```text
PID 不存在          → NEU_ERR_NOT_FOUND
已经 stopped 了     → NEU_OK + "PID 1 ('demo.bin') is already stopped."
正常停止            → 改状态 + "PID 1 ('demo.bin') stopped."
```

"再停一次"报错体验很差（用户会以为出 bug 了），所以做成幂等。
但"PID 根本不存在"必须报 `NOT_FOUND`，那说明用户敲错了。

### 4.4 上限 16 是故意的

上一份 handoff 的失败路径清单里有一条"进程表已满"。如果没有上限，这条路径永远
演示不出来。16 这个数字让 `run demo.bin` 连敲 16 次就能看到
`Error: run failed: capacity full.`，测试里也是这么验的。

---

## 5. 贯穿全局的那条线：所有权

把四个模块的指针关系画出来，这是整个项目最值得理解的一张图：

```text
fs_read()  ──借出──▶  const void *image   （文件系统拥有它）
                          │
                          │   NeuBoot 只读、不持有、不释放
                          ▼
process_create()  ──复制──▶  PCB->image    （进程拥有它，退出时 free）
```

相对的另一条：

```text
源文件->data ──memcpy──▶ 新文件->data    （两个文件各一份，都归文件系统）
```

**判断"要不要复制"的唯一标准**：这段内存的**生命周期**比对方短吗？短就得复制。

- 文件随时可能被删 → 进程必须复制；
- NeuBoot 只在一次函数调用里用它 → 不必复制。

---

## 6. 答辩最容易被追问的六个问题

1. **"`run` 之后把文件删了，进程还能跑吗？"**
   能。`process_create()` 复制了镜像，测试里有一条专门验证。

2. **"镜像复制了几次？"**
   一次，在 `process_create()`。`fs_read()` 是借用，NeuBoot 不持有。

3. **"为什么权限不在 CLI 判断？"**
   CLI 只是路由；授权放在操作入口，换前端或加调用方都不会绕过去。

4. **"截断的镜像怎么发现的？"**
   `payload_size` 必须严格等于 `文件长度 - 24`。少几个字节 → 长度对不上；
   多几个字节 → 尾部垃圾也对不上。

5. **"进程表满了返回什么？为什么要有上限？"**
   `NEU_ERR_FULL`，CLI 显示 `capacity full`。有限容量让"资源耗尽"变成一条
   可演示、可测试的路径。

6. **"文件名太长会怎样？"**
   直接 `NEU_ERR_INVALID` 拒绝，不截断。截断会让两个不同的名字静默撞车。

---

## 7. 建议自己动手跑三个实验

看代码不如看行为。编译好之后（见 [SETUP.md](SETUP.md)）：

```bash
# 实验 1：验证深拷贝——创建进程后删掉文件，进程还在
printf 'run demo.bin\ndelete demo.bin\nplist\n' | ./neuromini

# 实验 2：验证进程表上限（第 17 次才失败）
for i in $(seq 1 17); do echo "run demo.bin"; done | ./neuromini | grep -E 'Loaded|capacity'

# 实验 3：三种用户的权限差异
NEUMINIOS_USER=guest ./neuromini <<< "$(printf 'delete notes.txt\nlist\n')"
NEUMINIOS_USER=admin ./neuromini <<< "$(printf 'delete sys.bin\n')"
```

---

## 8. 想深入看代码，按这个顺序读

| 顺序 | 文件 | 为什么 |
|---|---|---|
| 1 | [src/main.c](../src/main.c) | 先看 `main()`（[第 124 行](../src/main.c#L124)）和分发，理解整体骨架 |
| 2 | [include/neu_common.h](../include/neu_common.h) | 状态码和容量常量，全局的"词汇表" |
| 3 | [src/file_system.c](../src/file_system.c) | 最容易理解的数据结构；`store_file()` 是核心 |
| 4 | [src/security.c](../src/security.c) | 两张表 + 一个函数，20 行逻辑 |
| 5 | [include/neu_image.h](../include/neu_image.h) → [src/neu_image.c](../src/neu_image.c) | 二进制格式，最考验"严谨" |
| 6 | [src/neuboot.c](../src/neuboot.c) | 把上面三个串起来的 80 行 |
| 7 | [src/process.c](../src/process.c) | 链表 + 资源生命周期 |
| 8 | [tests/test_neu.c](../tests/test_neu.c) | 看别人是怎么验证上面这些的 |
