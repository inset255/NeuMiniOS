# 四个模块的分工与边界

这份文档回答一个问题：**四个人各自负责什么，改哪个文件，不碰哪个文件。**

> 依据：`Operating Systems [Coursework] - 2026-27` 第 67 行 —
> "Each member of the team should focus on one of the subsystems (Process
> Management, File Management, Security and Bootloader) ... It is assumed all
> team members will be involved in developing the CLI."

---

## 一、一张表看清全部

| 负责人 | 模块 | 只改这两个文件 | 对外提供的函数 | 被谁调用 |
|---|---|---|---|---|
| **组员 1** | 进程管理 | `include/process.h`<br>`src/process.c` | `process_init` `process_shutdown`<br>`process_list` `process_stop`<br>`process_create` | `main.c`（plist / stop）<br>`neuboot.c`（run） |
| **组员 2** | 文件管理 | `include/file_system.h`<br>`src/file_system.c` | `fs_init` `fs_shutdown` `fs_list` `fs_view`<br>`fs_delete` `fs_copy` `fs_rename` `fs_read`<br>`fs_add` `fs_lookup` `fs_protect` `fs_unprotect`<br>`fs_count` `fs_used` | `main.c`、`neuboot.c`、`security.c` |
| **组员 3** | 安全 | `include/security.h`<br>`src/security.c` | `security_init` `security_shutdown`<br>`security_check` `security_current_user`<br>`security_login` `security_protect`<br>`security_unprotect` | `main.c`、`neuboot.c`<br>以及**所有文件操作**（见下） |
| **组员 4** | NeuBoot | `include/neuboot.h`<br>`src/neuboot.c` | `neuboot_init(folder)` `neuboot_shutdown`<br>`neuboot_run` | `main.c` |
| **全组** | CLI + 公共 | `src/main.c`<br>`src/common.c`<br>`include/neu_common.h` | `main`、`neu_status_string` | —— |

> `include/neu_common.h` 里放的是状态码、容量常量和版本号，属于**全组共管**：
> 要改先商量，因为四个人都依赖它。

---

## 二、依赖方向（谁可以调谁）

```text
                    main.c（CLI，全组共用）
                   /     |       |        \
                  /      |       |         \
          fs_*  /   process_* |  security_*  \  neuboot_*
               /       |       |              \
              v        v       v               v
      file_system.c  process.c  security.c  neuboot.c
              ^            |         |
              |            |         |  security_check() 要查文件的保护信息
              |            |         v
              |            |      file_system.c  (fs_lookup)
              |            |
              +------------+--- neuboot.c 内部：fs_read -> process_create
```

三条硬规则：

1. **`process.c` 不 include `file_system.h`**。它只知道"一段内存里的程序字节"，
   由 NeuBoot 把字节递给它。这样进程模块能单独测试。
2. **`security.c` 可以 include `file_system.h`**（它要读每个文件的保护字段），
   但**只能通过 `fs_lookup` / `fs_protect` / `fs_unprotect`**，不直接改字段。
3. **`main.c` 不做权限判断**。授权发生在各操作模块的入口，见 `docs/INTERFACES.md`。

---

## 三、每个人要交什么、怎么自测

### 组员 1 · 进程管理（`src/process.c`）

**要实现的语义**

- `run <file>` 必须 `fork()` 出新子进程，子进程 `execl()` 执行程序（Guide S7）。
- 最多同时管理 **5** 个进程，每个有唯一 ID。
- `plist` 打印 `ID / NAME / STATE / LINUX PID`。
- `stop <id>` 结束进程；结束后槽位要能被复用。
- 进程信息用**数组**（链表是加分项）。

**三个容易翻车的点**

1. `fork()` **之前**必须 `fflush(stdout)`，否则子进程会重复打印父进程缓冲区里的内容。
2. 把程序写到 `/tmp` 之后必须 `chmod(0700)`，否则 `execl` 返回 `EACCES`。
3. 子进程结束后要 `waitpid(WNOHANG)` 回收，否则连跑 5 次就"表满"，其实一个都没在跑。

**自测**

```bash
make && ./neuromini disk
$ run helloworld        # 立刻打印 Hello World
$ run worker            # 停在那里
$ plist                 # 看到 worker running
$ stop 1                # 再 plist 就没了
$ run worker            # 连开 6 次，第 6 次要报 capacity full
```

---

### 组员 2 · 文件管理（`src/file_system.c`）

**要实现的语义**

- 用**一整块内存**当 Disk Image（`NEU_DISK_SIZE` = 64 KB），所有文件字节都在里面。
- 用**链表**记录所有文件，每个节点有一个指向 Disk Image 内部的指针。
- 每个文件用 `malloc` 动态分配（Disk Image 本身也是 `malloc` 出来的）。
- 每个文件节点里存安全信息：`is_protected` / `owner` / `allowed[]`（Guide S8）。
- 删除释放节点；反复 copy/delete 之后要能压实回收，不能把 64 KB 耗光。

**三个容易翻车的点**

1. `fs_add()` 可能触发压实，**压实会移动所有 `->data`**。跨 `fs_add` 不要持有别人的
   data 指针——`fs_copy` 里先把源字节拷到临时缓冲，就是这个原因。
2. 复制一个受保护的文件，**保护信息要跟着走**，否则等于给了个绕过权限的后门。
3. 改名只改名，**不要丢掉安全字段**。

**自测**

```bash
$ list
$ view notes.txt
$ copy notes.txt b.txt
$ copy notes.txt b.txt      # → name conflict
$ rename b.txt c.txt
$ delete c.txt
$ list                      # 回到原来那几个
```

---

### 组员 3 · 安全（`src/security.c`）

**要实现的语义**

- 用户表 + 密码表，记住"当前是谁"；开机时由引导器调用 `security_set_boot_user()`
  把会话设成 **guest**（Guide S10 第 4 步）。
- `security_set_boot_user()` **不带参数**：只能设成 guest，否则任何调用方都能传
  `"root"` 免密提权。
- `login <user> <password>`：成功才切换用户；**失败必须保持原用户不变**。
- `protect <file> <user>`：**只有 root 能用**；可重复调用给多个人开权限；
  除 root 外，别人碰受保护文件一律拒绝。
- `unprotect <file>`：root 专用（加分项）。
- 每个文件一开始都不受保护。

**一条最重要的设计**

**权限判断只有一个入口 `security_check()`**，由各操作模块在自己的入口调用：

| 谁调 | 传什么 |
|---|---|
| `fs_list` | `security_check("list", NULL)` |
| `fs_view` | `security_check("view", name)` |
| `fs_delete` | `security_check("delete", name)` |
| `fs_copy` | 读源 `view` + 建目标 `copy` |
| `fs_rename` | 旧名 `rename` + 新名 `rename` |
| `neuboot_run` | `security_check("run", name)` |

只在 CLI 里判断，将来多一个调用方就绕过去了。

**自测**

```bash
$ protect notes.txt alice        # 你是 guest → permission denied
$ login root root
$ protect notes.txt alice        # 成功
$ login guest guest
$ view notes.txt                 # permission denied
$ login alice 1234
$ view notes.txt                 # 可以看
$ login root wrong               # 失败，当前用户仍是 alice
$ view notes.txt                 # 仍然可以看 ← 证明失败登录没踢掉人
```

---

### 组员 4 · NeuBoot（`src/neuboot.c`）

**要实现的语义**（Guide S10 五步）

```text
1 Create the Disk Image in memory            → fs_init()
2 Load every program and data file from      → 扫 Linux 文件夹（opendir/readdir）
  your folder on Linux
3 Add each file to the file list, with its   → fs_add(name, bytes, size, is_elf)
  place in memory
4 Set the logged-in user to guest            → **security_set_boot_user()**（显式调用，检查返回值）
5 Start the CLI                              → 由 main.c 的循环接手
```

> 第 4 步是**动作**，不是"读一下当前是谁然后打印"。如果只打印，`security_init()`
> 的默认值一改，引导器就会静默启动成别的用户，S10 第 4 步等于没实现。

**加分项**：5 步的启动信息全部打印（文件名、大小、Disk Image 大小、装载进度）。

**三个容易翻车的点**

1. `main.c` **不再自己调 `fs_init()`**——建 Disk Image 是引导器的第 1 步。
2. 判断"是不是程序"的方法自选；这里读前 4 个字节看是不是 `0x7f 'E' 'L' 'F'`，
   不看后缀，所以 `helloworld`（无扩展名）也认得出来。
3. `run` 自己**不要**再校验"镜像格式"——真正执行的是 Linux 上的可执行文件，能不能跑由 `exec` 说了算。

**自测**

```bash
./neuromini disk        # 注意要传文件夹名
# 期望看到 5 行 [BOOT] 和每个文件的装载记录
./neuromini             # 不传时默认就是 disk
./neuromini /tmp/xxx    # 目录不存在时应该能进系统（list 为空），不能崩
```

---

## 四、合并规则（避免互相踩）

1. **只改自己那两个文件**。`src/main.c`、`include/neu_common.h` 要改就在群里说。
2. **改接口签名 = 全组一起改**。签名是合同，不是私人物品。
3. 每次提交前跑一遍：`make clean && make && make test && make smoke`。
4. 有疑问时，先看 `docs/INTERFACES.md` 里这个函数的契约，再问人。

---

## 五、当前进度（2026-12-07）

| 模块 | 状态 | 备注 |
|---|---|---|
| CLI（全组） | ✅ 十条命令 + `help`/`exit`/`unprotect` | 提示符 `$`，长行丢弃，逐级初始化 |
| 文件管理 | ✅ 64 KB Disk Image + 链表 + 每文件安全字段 | 压实可回收，深拷贝，保护信息随复制 |
| 安全 | ✅ 用户表 + login + protect/unprotect + 白名单 | 失败登录不改用户；非 root 不泄漏文件存在性 |
| NeuBoot | ✅ 五步 + 启动信息 + ELF 识别 | 目录不存在也能进系统 |
| 进程管理 | ✅ fork + execl + waitpid + kill，上限 5 | `run` 会等约 100 ms 让秒退程序的输出先出来 |

**测试**：`make test` → 126 项检查全过；`python3 tests/cli_test.py` → 10/10 场景通过。

**还差**：演示视频（`.mp4`，≤15 分钟，四人出镜）、打包 zip、加分项里的"命令历史"和"目录层级"。
