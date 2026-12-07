# NeuMiniOS 课业总览（开新对话用）

> **这份文档管"学习/作业"这一侧。** Git 操作看 [GIT.md](GIT.md)，其余分工见文末文档地图。
> 目的：一个文件说清「这门课要什么、我们做到哪、还差什么、怎么答辩」。

---

## 0. 一句话 + 时间线

> UWE **Operating Systems 2026-27** 课程大作业 50%：用 C 写一个跑在 Linux 上的迷你 OS
> **NeuMiniOS**，4 人一组，一人一个子系统 + 共写 CLI。

| 时间 | 事 |
|---|---|
| 现在 | 代码已完成并验证：**10 条命令、4 个子系统、2 个加分项** |
| **明天** | **Technical Review 1**（10 分钟桌边问答，占 20%） |
| **2026-12-16 23:59 CST** | 交作业（zip：全部 `.c`/`.h` + 演示视频 `.mp4`），**不接受迟交** |
| 2027-01-26 | Technical Review 2（占 30%）+ 出分 |

**总分配**：Task 1 实施 50% ／ Review 1 = 20% ／ Review 2 = 30%。
Task 2 是**个人分**（不是团队分）。

---

## 1. 这门课到底要什么（S 编号 = Coursework Guide 页码）

| 编号 | 要求 | 我们的实现 | 状态 |
|---|---|---|---|
| **S6** | 提示符用 `$` | `printf("$ ")` | ✅ |
| **S6** | 每个命令输出后换行、再显示提示符 | CLI 循环 | ✅ |
| **S6** 加分 | 命令历史（↑ 翻上一条） | 未做 | ❌ |
| **S7** | 最多 5 个进程、唯一 ID、**数组**管理 | `NEU_MAX_PROCESSES 5` + `process_table[]` | ✅ |
| **S7** | 每条 `run` 用 **`fork()`** 起子进程 | `fork` + `execl` + `waitpid` + `kill` | ✅ |
| **S7** | `plist` / `stop` | 已实现 | ✅ |
| **S7** 加分 | 进程改用**链表** | 未做（基线要求数组） | ❌ |
| **S8** | 一整块内存当 **Disk Image** | `NEU_DISK_SIZE` = 64 KB，一次 `malloc` | ✅ |
| **S8** | 用**链表**记录文件，节点指向内容 | `FileEntry.next` + `file_head` | ✅ |
| **S8** | 每个文件动态分配 | `disk_alloc()` 在 Disk Image 里切块 | ✅ |
| **S8** | 每个文件存**安全信息** | `is_protected` / `owner` / `allowed[]` | ✅ |
| **S8** | `run` 把程序抽出到 Linux 并设权限 | 写 `/tmp/neu_run_<id>` + `chmod 0700` | ✅ |
| **S8** 加分 | 目录层级 + `cd` / `mkdir` | 未做 | ❌ |
| **S9** | `login <user> <password>`：用户表 + 记住当前用户 | 用户表 + `current_user` | ✅ |
| **S9** | 登录成功顶掉前一个人；失败**不改**当前用户 | 校验后才写 `current_user` | ✅ |
| **S9** | `protect <file> <user>`：**只有 root**；可重复授权 | `security_protect` → `fs_protect` 追加白名单 | ✅ |
| **S9** | 受保护文件只有 root + 白名单能 view/run | `security_check()` | ✅ |
| **S9** | 每个文件初始不受保护 | `FileEntry` 初始为 0 | ✅ |
| **S9** 加分 | `unprotect`（root 撤销保护） | 已实现 | ✅ |
| **S10** | 五步引导：建 Disk Image → 装载 → 建链表 → 设 guest → 启动 CLI | `neuboot_init()` 五步，逐条打印 | ✅ |
| **S10** 加分 | 启动信息（装载文件、Disk Image 大小、步骤） | 五步 + 每个文件大小 + 用量 | ✅ |
| **S11** | **十条命令** | 全部接上 | ✅ |
| — | 编译零警告 | `-Wall -Wextra -Wpedantic` → 0 warning | ✅ |
| — | 演示视频 `.mp4` ≤15 分钟、四人出镜 | 未录 | ❌ |

**加分项：2 / 5**（启动信息 ✅、`unprotect` ✅；命令历史 ❌、进程链表 ❌、目录层级 ❌）

---

## 2. 现在的实际状态（可复现）

```text
版本      0.3.0
环境      WSL2 Ubuntu + GCC 15.2.0 + GNU Make 4.4.1
编译      make clean && make  → 0 warning / 0 error
模块测试  make test            → 126 项检查，0 个失败
端到端    python3 tests/cli_test.py → 10/10 场景通过
内存      ASan + UBSan + LeakSanitizer → 无报告
清理      退出后无 /tmp 残留、无孤儿进程
```

---

## 3. 十条命令速查

| 命令 | 作用 | 模块 |
|---|---|---|
| `list` | 列出 Disk Image 里的文件 | 文件 |
| `view <file>` | 看内容（文本原样 / 二进制十六进制） | 文件 |
| `delete <file>` | 删除（字节留空洞，靠压实回收） | 文件 |
| `copy <file> <new>` | 复制（**副本继承保护设置**） | 文件 |
| `rename <file> <new>` | 改名 | 文件 |
| `run <file>` | **fork + exec** 执行程序 | 进程 |
| `plist` | 列出运行中的进程 | 进程 |
| `stop <id>` | 停止进程（SIGTERM，超时升级 SIGKILL） | 进程 |
| `login <user> <pw>` | 切换用户 | 安全 |
| `protect <file> <user>` | root 专用，给某用户开权限 | 安全 |
| `unprotect <file>` | root 专用（**加分项**） | 安全 |
| `help` / `exit` | 帮助 / 退出 | CLI |

**演示账号**：`guest/guest`（开机默认）、`root/root`（唯一能用 protect）、`alice/1234`。

---

## 4. 四个模块：谁负责 + 一句话原理

| 负责人 | 模块 | 文件 | 一句话 |
|---|---|---|---|
| 组员 1 | 进程管理 | `src/process.c` | `fork` 出子进程跑程序，数组管 5 个槽位，`stop` 先 SIGTERM 再 SIGKILL |
| 组员 2 | 文件管理 | `src/file_system.c` | 64 KB Disk Image + 链表，删除留空洞、靠压实回收 |
| 组员 3 | 安全 | `src/security.c` | 用户表 + 每文件白名单；`security_check()` 是唯一授权入口 |
| 组员 4 | **NeuBoot（你）** | `src/neuboot.c` | 五步引导：建 Disk Image、扫文件夹装载、设 guest、交棒 CLI |
| 全组 | CLI + 公共 | `src/main.c`、`src/common.c` | 解析分发 + 状态码翻译 |

**模块依赖**（面谈集成题）：

```text
main.c ──► 四个模块
neuboot.c ──► file_system（fs_read / fs_add）、security（security_check / set_boot_user）、process（process_create）
security.c ──► file_system（fs_lookup / fs_protect / fs_unprotect）
file_system.c ──► security（security_check）
process.c ──► 谁都不依赖（只吃一段内存字节）
```

---

## 5. 关键设计决策（面谈必问，8 条）

| 决策 | 一句话理由 |
|---|---|
| Disk Image 用一整块 64 KB 内存 | S8 原文要求；比"每文件各自 malloc"更像真实 OS |
| 文件用链表不是数组 | S8 要求"linked list + 指向内容的指针" |
| 删除留空洞、靠压实回收 | 链表节点删了但字节还在；不压实会很快耗尽 64 KB |
| 副本继承保护设置 | 否则 `copy 受保护文件 新名` 就是绕过权限的后门 |
| `process.c` 不认识文件系统 | 只吃"内存里的程序字节"，可单独测试、换实现不影响 |
| `security_check()` 是唯一授权入口 | 只在 CLI 判断的话，多一个调用方就绕过去了 |
| `security_set_boot_user()` **无参数** | S10 第 4 步必须真执行；但带参数等于开放免密提权 |
| `-D_POSIX_C_SOURCE=200809L` | `-std=c11` 下 glibc 隐藏 `fork`/`kill`/`opendir` |

---

## 6. 技术坑清单（踩过，别再踩）

| 现象 | 原因 | 解决 |
|---|---|---|
| `implicit declaration of 'fork'/'kill'/'opendir'` | `-std=c11` 隐藏 POSIX | 加 `-D_POSIX_C_SOURCE=200809L` |
| `implicit declaration of 'usleep'` | POSIX 2008 移除了它 | 用 `nanosleep`（`<time.h>`） |
| `execl` 返回 `EACCES` | `/tmp` 文件没有 x 位 | `chmod(path, 0700)` |
| 提示符/输出重复打印两次 | fork 前没 `fflush(stdout)` | `fflush` 后再 `fork` |
| 连跑 5 次就 "capacity full" | 僵尸进程没回收 | `waitpid(..., WNOHANG)` |
| `Hello World` 跑到提示符后面 | 父进程没等子进程 | fork 后轮询 `waitpid` 约 100 ms |
| 反复 copy/delete 后 64 KB 耗尽 | 没做压实 | `fs_add` 时触发 `fs_compact` |
| ASan 报 read of size 1 | 跨 `fs_add` 持有 `->data`（压实会移动） | 先拷到临时缓冲 |
| Makefile `missing separator` | recipe 行被改成空格 | 必须 TAB |
| Windows 上跑不起来 | `fork` 是 POSIX | 必须 WSL/Linux |

---

## 7. 两次 Review 怎么评分、怎么准备

### 7.1 机制

- **桌边问答**，不是上台演讲；全组 10 分钟，每人约 2 分钟
- **全员必须到场**，缺席该次 0 分
- 可以被要求演示或解释代码

### 7.2 评分权重

| Meeting | 占 Task 2 | 占课程总分 | 评分项 |
|---|---|---|---|
| **Review 1**（明天） | 40% | 20% | 技术理解 40% ／ **进展与个人贡献 40%** ／ 回答 20% |
| Review 2（1 月） | 60% | 30% | 技术理解 40% ／ 代码解释 30% ／ 回答 30% |

### 7.3 你的准备材料

你的完整答辩手册：**[REVIEW1-NeuBoot.md](REVIEW1-NeuBoot.md)**（700 行，含 8 问答案、
15 条追问、行号表、英文口语卡片、演示脚本）。

**最少要背下来的**：

```text
五步（S10）：fs_init → load_folder → fs_add → security_set_boot_user → 返回 main 启动 CLI
装载循环：opendir → readdir → 跳过 . / .. → stat+S_ISREG 过滤 → fopen("rb")
          → malloc(size+1) → fread → fs_add(复制) → free(临时缓冲)
run 链路：security_check("run") → fs_read(借指针) → process_create(fork+exec)
数字：5 步 / 64 KB / 5 进程 / 49 字符 / 4 字节 ELF 魔数
```

---

## 8. 交付物与截止

**2026-12-16 23:59 CST** 前交一个 zip，内含：

| 必须 | 内容 |
|---|---|
| 全部 `.c` / `.h` | `src/` + `include/`（7 个 `.c` + 6 个 `.h`） |
| 演示视频 `.mp4` | **≤15 分钟，四个人都要出镜** |
| 打包要求 | **不要**带 `src/*.o`、`src/*.d`、`neuromini`、`disk/helloworld`、`disk/worker` |

**视频必须拍到**（没拍到不给分）：

1. NeuBoot 启动（五步信息）
2. **十条命令**逐条 + 结果（例如 `delete` 后 `list` 证明没了）
3. **每个加分项**（启动信息、`unprotect`）

---

## 9. 还差什么（按优先级）

| 优先级 | 事项 | 谁 |
|---|---|---|
| 🔴 1 | **明天 Review 1**（全员到场 + 各自准备） | 全组 |
| 🔴 2 | **录演示视频**（≤15 分钟，四人出镜） | 全组 |
| 🟡 3 | **打包 zip** 并解压到干净目录验证一次 | 全组 |
| 🟡 4 | 加分项补做（`unprotect`/启动信息已有，还差 3 个） | 按模块 |
| 🟢 5 | 每个人能讲清自己的文件（Task 2 个人分） | 各自 |

---

## 10. 文档地图（别开错文件）

| 我想知道 | 看这份 |
|---|---|
| **课业全景、还差什么**（本文） | `docs/COURSEWORK.md` |
| Git 怎么用、冲突怎么解 | [GIT.md](GIT.md) |
| 我的答辩稿（NeuBoot） | [REVIEW1-NeuBoot.md](REVIEW1-NeuBoot.md) |
| 四个人各改哪个文件、怎么自测 | [MODULES.md](MODULES.md) |
| 函数签名 / 返回码 / 所有权 / 权限矩阵 | [INTERFACES.md](INTERFACES.md) |
| 把程序跑起来（一页纸） | [QUICKSTART.md](QUICKSTART.md) |
| 环境搭建 + 排错表 | [SETUP.md](SETUP.md) |
| 从零装 WSL 到跑通 | [TUTORIAL.md](TUTORIAL.md) |
| 当前状态、验证证据、遗留项 | [../HANDOFF.md](../HANDOFF.md) |
| 作业原文（英文） | 课程包里的 `Operating Systems [Coursework] - 2026-27.docx` |

---

## 11. 开新对话时这样说

> 我在做 UWE 操作系统课的大作业 **NeuMiniOS**（4 人小组，纯 C，跑在 Linux/WSL 上）：
> 迷你 OS，含 CLI + 进程管理 + 文件管理 + 安全 + 引导器。
> 代码已经完成，**126 项测试全过**，明天要做 Technical Review 1（10 分钟桌边问答，个人分）。
> 我负责 **NeuBoot 引导器**（`src/neuboot.c`）。
> 文档在仓库 `docs/COURSEWORK.md`（课业全景）和 `docs/REVIEW1-NeuBoot.md`（我的答辩稿）。
> **我只需要课业/答辩相关的建议，不要动 git 操作、不要改代码。**

---

## 12. 常用命令速查（WSL 里）

```bash
cd "/mnt/d/operation system/NeuMiniOS"

make clean && make            # 编译（必须 0 warning）
make test                     # 126 项测试
make smoke                    # 冒烟输入
python3 tests/cli_test.py     # 10 个端到端场景
./neuromini                   # 运行（默认从 ./disk 装载）
./neuromini /some/folder      # 从别的文件夹装载
```

```text
# 演示常用
list
run helloworld        ← 打印 Hello World（子进程真执行）
run worker            ← 长驻，用来演示 plist / stop
plist
stop 1
login root root
protect notes.txt alice
unprotect notes.txt
exit
```
