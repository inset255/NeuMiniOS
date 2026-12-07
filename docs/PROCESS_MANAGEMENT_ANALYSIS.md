# Process Management.zip 分析与 NeuMiniOS 对照报告

> ⚠️ **历史文档（2026-12-06 撰写）**
> 本文分析的是 **0.2.0 时代**的工程（当时还没有 Disk Image、没有 fork、没有 login/protect）。
> 2026-12-07 工程已迁移到 **0.3.0**，接口和行为都变了：
> 现在的接口请以 [INTERFACES.md](INTERFACES.md) 为准，分工看 [MODULES.md](MODULES.md)。
> 本文保留，是因为它对"进程管理那份实现"的评估和取舍分析仍然有参考价值。

> 分析对象：附件 Process Management.zip
> 原始只读路径：C:\Users\de'l'l\.dsh\attachments\v1\files\e4\e4924fbfa58505fa3d18be5ae5fec30d574f6c71036d139009c881cc0fcf18bb\Process Management.zip
> 工作副本：D:\operation system\_incoming\Process Management\Process Management.zip
> 解压目录：D:\operation system\_incoming\Process Management\extracted\Process Management
> 对照工程：D:\operation system\NeuMiniOS
> 约束：只分析和写报告；未修改 NeuMiniOS/src 或 NeuMiniOS/include。原 zip 未改动，工作副本与原文件 SHA-256 一致。

---

## 0. 结论摘要

1. **不是课程提供的 starter/项目模板。** 它更像某位学生（文档署名 Person 1）为 Technical Review 1 准备的个人 Process Management 实现与演示包：有 Mock CLI、学习笔记、答辩问答和 AI 使用声明模板，但没有官方课程 brief、完整评分表、Makefile/CMake、自动化测试或课程 starter 结构。
2. 压缩包实际编码的设计是：run <program>、plist、stop <process id>；Linux fork()/execv() 启动真实子进程；waitpid(..., WNOHANG) 回收僵尸；kill(..., SIGTERM) + waitpid() 停止；进程表最多 5 个槽位，后续计划改单链表。这些是实现者自述的课程要求/加分项，压缩包内没有附课程原文，不能逐条视为已核实官方要求。
3. **现有 NeuMiniOS 的 process_create()/process_list()/process_stop() 与压缩包接口不匹配。** 现有接口以已加载内存镜像为输入并返回统一 NeuStatus；压缩包以 test_progs/ 下程序名为输入，直接管理 Linux 子进程，返回 int，且没有 process_create()。
4. 两种模型所有权和生命周期不同：现有是模拟加载 + 进程模块深拷贝镜像；压缩包是真实 fork/exec 子进程 + 路径交给 Linux。未先决定 NeuMiniOS 是否真的执行宿主 Linux 程序前，不能直接合并压缩包代码。
5. 对第三子系统 NeuBoot 的影响：压缩包 run 绕过 NeuBoot、文件系统和 Security，直接访问 test_progs/<name>，照搬会破坏现有 CLI -> Security -> File System -> NeuBoot -> Process 链路。若保留 NeuBoot，必须保留 NeuBoot 校验并交接、Process 复制并拥有镜像的边界。
6. 必须由 Lead 决策：保留当前镜像装载/模拟进程模型，还是改为压缩包真实 Linux 子进程执行模型；进程上限是 5 还是现有 16。这是接口和验收口径的分叉点。

---

## 1. 压缩包文件清单与读取情况

压缩包共 13 个 Zip entry：2 个目录 entry（根目录、test_progs/）和 11 个普通文件。所有文本文件均已读取；三个 ELF 可执行文件不是源码，做了文件类型、ELF 头、符号表和可打印字符串检查，未反编译，也未在 Windows 上执行。

| 相对路径 | 字节数 | 类型 | 内容摘要 |
|---|---:|---|---|
| AI_USAGE_NOTE.md | 2,041 | Markdown | AI 使用说明模板；含 [Your name] 等未填占位符，并要求提交前删除填写说明。 |
| main.c | 4,031 | C 源码 | 临时 Mock CLI；fgets/strtok 解析；分发 run、plist、stop、help、exit；退出时 process_shutdown()。 |
| neuminios_pm | 21,896 | ELF64 可执行文件 | 由 main.c + process.c 编译的 Linux PIE；符号和字符串含 process_run、process_stop、test_progs。 |
| process.c | 15,860 | C 源码 | 静态数组进程表、fork/execv、waitpid 回收、kill 停止、内部 ID 与 Linux PID 映射、Security/File 占位函数。 |
| process.h | 3,082 | C 头文件 | 公开 Process 结构体和 7 个函数；MAX_PROCESSES 5、MAX_NAME_LEN 64、PROGRAM_FOLDER test_progs。 |
| README_STUDY_GUIDE.md | 13,311 | Markdown | Review 1 的代码精讲和演示手册；流程图、逐文件说明、编译命令、演示脚本、已知局限。 |
| REVIEW1_QA.md | 13,541 | Markdown | Review 1 模拟问答；含评分口径一行：Meeting 1 占总分 20%，Technical understanding 40%、Progress & own work 40%、Answering questions 20%。 |
| test_progs/helloworld | 15,968 | ELF64 可执行文件 | 测试程序；字符串含 Hello World，对应 helloworld.c。 |
| test_progs/helloworld.c | 461 | C 源码 | 打印 Hello World 后正常退出，用来演示自然结束和回收。 |
| test_progs/worker | 16,136 | ELF64 可执行文件 | 测试程序；字符串含 [worker] started... 与心跳输出，对应 worker.c。 |
| test_progs/worker.c | 1,223 | C 源码 | while(1) + sleep(1) 的后台测试程序，用来演示 plist、stop 和僵尸回收。 |

**Zip SHA-256：** E4924FBFA58505FA3D18BE5AE5FEC30D574F6C71036D139009C881CC0FCF18BB

三个 ELF 的头部信息均为 ELF64、little-endian、e_type=3（ET_DYN/PIE）、e_machine=62（x86-64），动态链接 glibc，编译注释为 Ubuntu GCC 13.3.0。它们不能在原生 Windows 直接运行，需要 Linux/WSL。压缩包没有 Makefile、CMake、Visual Studio 工程、自动化测试或老师发布的原始 brief。

---

## 2. 它是不是课程提供的项目模板/starter code

### 2.1 判断：不是

依据均来自压缩包本身：

- main.c:5 明确写临时命令行测试外壳（Mock CLI），用途是 Technical Review 1 独立演示和测试我的 Process Management 模块。
- README_STUDY_GUIDE.md:4 写负责人 Person 1（Process Management）、用途 Technical Review 1（进度汇报 + 代码演示）。
- AI_USAGE_NOTE.md 明确说 AI generated a first version of process.h, process.c, the mock CLI main.c and the two test programs，且保留 [Your name]、[Team name / number] 等模板占位符，说明这是个人/AI 辅助的 Review 交付草稿。
- 目录中只有个人模块代码、测试程序和演示文档；没有官方总项目骨架、全组接口、构建脚本、评分细则或 Starter 目录。
- 文档出现个人路径 /mnt/c/Users/陆彬诚/Desktop/操作系统/Process Management，说明它是某个学生本地工程的一部分。

因此，不能把它当作老师给的课程模板或必须照抄的接口。它可以作为参考实现、演示脚本和设计意见来源。

### 2.2 压缩包实际编码/声称的要求

下表区分代码/文档明确写出与能从压缩包独立核实的内容。压缩包没有附课程 brief，所以官方真实性均只能写待核对。

| 主题 | 压缩包中的说法或实现 | 证据 | 核实状态 |
|---|---|---|---|
| 三个命令 | run <program>、plist、stop <process id> | process.h；main.c 分发 | 压缩包明确，但是否为完整官方命令集未知 |
| 真实进程 | fork() 创建子进程，execv() 执行程序，父进程不阻塞 | process.c 的 process_run() | 压缩包明确；属于实现选择 |
| 后台运行 | run 后 CLI 立即回到提示符；plist/stop 管理子进程 | README_STUDY_GUIDE.md；process.c | 压缩包明确 |
| 僵尸回收 | waitpid(-1, &status, WNOHANG) 在 run/plist/stop 前循环回收 | process.c:216-237 | 压缩包明确 |
| 停止 | kill(linux_pid, SIGTERM) 后阻塞 waitpid(pid, ...) 再清空槽位 | process.c:377-427 | 压缩包明确；有阻塞风险 |
| 内部 ID 与 Linux PID | 内部 id 从 1 递增不复用；linux_pid 是内核值 | process.h:34-42 | 压缩包明确 |
| 进程表 | 静态数组最多 5 个槽位；计划改单链表 | process.h:20；process.c:33；README 第 6 节 | 5 个上限只有代码注释，未见官方原文 |
| PCB | id、linux_pid、name[64]、state[16]、is_active | process.h:34-42 | 压缩包明确；简化 PCB |
| 状态 | 表格打印 Running/Empty；问答口头描述 New/Ready/Running/Waiting/Terminated/Zombie | process.c:180、process.c:330；REVIEW1_QA.md Q10 | 代码实际只保存 Running/Empty，没有完整状态机 |
| 容量到达后 | 第 6 个进程报 process table is full (max 5)，提示 stop 释放槽位 | process.c:269-276 | 压缩包明确 |
| Security 对接 | security_can_run() 恒返回 1；未来检查当前用户、protect、root/授权 | process.c:132-143 | 仅占位，未实现 |
| File Management 对接 | file_export_program() 拼 test_progs/<name> 并 access(X_OK)；未来从 Disk Image 导出到 /tmp + chmod | process.c:146-171 | 仅占位，未实现 |
| 单链表加分 | 计划 malloc 节点、尾部插入、stop/reap 摘链并 free、plist 遍历 | README 第 6 节；REVIEW1_QA.md Q14 | 文档称加分项，未见官方评分表原文 |
| Review 1 评分 | Meeting 1 占总分 20%；Technical understanding 40%、Progress & own work 40%、Answering questions 20% | REVIEW1_QA.md:3 | 只有一行，未附完整评分表，待核对 |
| AI 使用声明 | 课程要求 AI 写代码时附说明，答辩会问 | AI_USAGE_NOTE.md:3 | 压缩包自述，待核对课程原文 |

### 2.3 压缩包没有回答的关键要求

- run <file> 中的 file 应是 NeuMiniOS 镜像、Linux 原生 ELF，还是普通文本/程序？压缩包默认是 Linux ELF 路径。
- 是否真的需要 NeuMiniOS 自己实现调度器、就绪队列、时间片和上下文切换？压缩包把调度交给 Linux，自身只记录进程表。
- 进程上限到底是多少？压缩包注释写 5，当前工程写 16，二者冲突且都没有官方 brief 随包。
- stop 后进程记录应该删除还是保留为 STOPPED/TERMINATED？压缩包删除槽位，当前工程保留节点。
- 受保护文件是否允许普通用户 run？压缩包注释说 protect 后只有 root/授权用户可以运行；当前工程安全模型说 view/run 仍允许，只有写类操作被拒绝。
- 对输出文本、命令名、PID 类型、错误码是否有统一要求？压缩包和当前工程约定不同。

---

## 3. 压缩包的关键代码与接口

### 3.1 公开接口（process.h:44-65）

~~~c
void process_init(void);
int  process_run(const char *program_name);
void process_list(void);
int  process_stop(const char *id_text);
void process_reap_finished(void);
int  process_count(void);
void process_shutdown(void);
~~~

### 3.2 PCB 结构（process.h:34-42）

~~~c
typedef struct Process {
    int   id;              /* NeuMiniOS 内部 ID：1,2,3...，不重复使用 */
    pid_t linux_pid;       /* fork() 返回的 Linux 内核 PID */
    char  name[MAX_NAME_LEN];
    char  state[MAX_STATE_LEN];
    int   is_active;
    /* 升级为单链表时：struct Process *next; */
} Process;
~~~

### 3.3 运行流程（process.c:244-345）

process_run(program_name) 的实际顺序：

1. 检查参数非空、名称长度、拒绝包含 / 的路径；
2. 先调用 process_reap_finished()，释放已经自然结束的子进程槽位；
3. 在 5 个槽位中找空闲槽；
4. 调用 security_can_run() 占位函数，恒返回允许；
5. 调用 file_export_program() 拼出 test_progs/<program_name>，用 access(X_OK) 检查；
6. fflush(stdout) 后 fork()；
7. 子进程 execv(exec_path, child_argv)，失败则 perror + _exit(1)；
8. 父进程写入 id、linux_pid、name、state=Running，打印 Started，usleep(200000) 后再次回收；
9. 返回内部 ID。
### 3.4 回收和停止

- 回收：process_reap_finished() 用 waitpid(-1, &status, WNOHANG) 循环取已结束子进程，按 Linux PID 找到槽位，打印退出原因，然后 clear_slot()（process.c:216-237）。
- 停止：process_stop(id_text) 自己解析字符串 ID，先回收，再按内部 ID 找槽位，kill(pid, SIGTERM)，然后阻塞 waitpid(pid, &status, 0)，最后清空槽位（process.c:377-427）。
- 退出：process_shutdown() 对每个活动槽位发 SIGTERM，阻塞等待并清空（process.c:431-453）。

### 3.5 代码层面的风险/局限

这些是代码本身的行为，不代表官方评分点：

1. process_stop() 可能永久阻塞：如果子进程忽略 SIGTERM，waitpid(pid, &status, 0) 不返回；压缩包 README 也把它列为已知局限，建议超时后 SIGKILL。
2. process_shutdown() 同样可能阻塞：对不响应 SIGTERM 的进程逐个阻塞等待。
3. execv() 失败无法同步反馈给 run 的返回值：父进程已经登记并打印 Started，子进程才 _exit(1)；只能在下一次回收时显示失败。若要求 run 立即报告启动失败，需要父子同步管道或先验证可执行性。
4. process_list() 没有返回状态；错误/权限无法用统一状态码交回 CLI，和当前工程 NEU_ERR_* 体系不兼容。
5. Security/File 都是占位函数：security_can_run() 恒允许；程序路径直接拼 test_progs/，不经过内存文件系统和 NeuBoot 的镜像校验。
6. 进程表顺序是数组槽位顺序：槽位复用后 plist 不一定按创建顺序显示；README 自己把它当作改链表的理由之一。
7. 状态被简化为 Running/Empty：REVIEW1_QA.md 口头描述 New/Ready/Waiting/Terminated/Zombie，但代码没有完整状态迁移。
8. 没有 Makefile、没有自动化测试、二进制是 Linux ELF：在 Windows 只能查看源码；实际验证需 WSL/Ubuntu。

---

## 4. 与现有 NeuMiniOS 骨架的逐项对照

### 4.1 接口对照表

| 维度 | 压缩包 Process Management | 当前 NeuMiniOS | 兼容性 |
|---|---|---|---|
| 初始化 | void process_init(void) | int process_init(void)，返回 NEU_OK | 否，返回类型不同 |
| 创建/启动 | int process_run(const char *program_name)，直接 fork/exec | int process_create(const char *name, const void *image, size_t image_size, int *out_pid)，只创建 PCB 并复制镜像 | 否，入口模型完全不同 |
| 列表 | void process_list(void) | int process_list(void)，返回状态码 | 否，返回类型/错误处理不同 |
| 停止 | int process_stop(const char *id_text)，内部解析字符串，成功 0/失败 -1 | int process_stop(int pid)，CLI 已解析正整数，返回 NEU_ERR_* | 否，参数类型/返回语义不同 |
| 回收 | public void process_reap_finished(void) | 无公开回收函数；当前没有真实子进程 | 否 |
| 计数 | public int process_count(void) | 无公开计数函数；process_list 内部使用静态计数 | 否 |
| 退出 | void process_shutdown(void)，kill/reap 所有子进程 | void process_shutdown(void)，遍历链表 free 镜像和 PCB | 函数名同，生命周期语义不同 |
| 进程表 | static Process process_table[5] | static NeuProcess *process_head 单链表 | 否，容量与结构不同 |
| PCB 可见性 | Process 结构体公开，state 是字符串 | NeuProcess 不透明，字段只在 process.c 可见，state 是枚举 | 否，封装方式不同 |
| PCB 字段 | id、linux_pid、name[64]、state[16]、is_active | pid、name、state、image、image_size、next | 部分重叠，核心字段不同 |
| PID | 内部 id + Linux pid_t 两套编号 | 只有内部 pid（next_pid++） | 压缩包多一套宿主 PID |
| 状态 | 字符串，代码实际用 Running/Empty | READY/RUNNING/STOPPED/TERMINATED 枚举 | 否，表示法与迁移语义不同 |
| 容量 | 5 | 16（NEU_MAX_PROCESSES） | 否，需 Lead 核对官方要求 |
| 镜像 | 不保存镜像，直接使用 test_progs/ 路径 | 深拷贝 image 和 image_size，进程拥有独立副本 | 否，所有权模型不同 |
| 安全 | security_can_run() 占位，恒允许 | security_check(run/plist/stop) 已接入 | 当前更完整 |
| 文件/加载 | file_export_program() 占位，拼路径 | fs_read() + neu_image_validate() + process_create() | 当前链路完整 |
| 子进程/僵尸 | 真实 Linux 子进程，waitpid(WNOHANG) | 目前没有真实子进程，无僵尸回收逻辑 | 压缩包更接近真实 OS 执行 |
| stop 后 | 清空槽位，进程从表消失，容量释放 | 置为 PROCESS_STOPPED，节点保留，仍占容量 | 否，验收输出/容量行为不同 |
| 构建/测试 | 只有 README 手工 gcc 命令和预编译 ELF | Makefile + 模块测试 + smoke + CLI 测试 | 压缩包不能直接替代 |
### 4.2 三个重点接口的直接回答

**（1）process_create() 是否匹配？** 不匹配。当前接口是 int process_create(const char *name, const void *image, size_t image_size, int *out_pid)，要求调用者先把程序镜像加载好，并约定镜像借用、进程模块负责深拷贝。压缩包没有这个函数，也没有 image/image_size 概念；它只有 process_run(const char *program_name)，在函数内部从 test_progs/ 找可执行文件并 fork/execv。两者不是同一个抽象层级：一个是装载后的 PCB 创建，一个是路径驱动的真实进程启动。

**（2）process_list() 是否匹配？** 名字相同，但接口和职责不同。压缩包是 void process_list(void)，只负责打印；当前是 int process_list(void)，先做 security_check(plist, NULL) 并返回 NEU_OK/NEU_ERR_*。CLI 的 report_status(plist, process_list()) 依赖返回值，不能直接塞入压缩包版本。

**（3）process_stop() 是否匹配？** 不匹配。压缩包是 int process_stop(const char *id_text)：在进程模块内部做字符串解析，成功 0、失败 -1，并自己打印错误；当前是 int process_stop(int pid)：CLI 已用 parse_pid() 把输入转成正整数，进程模块返回统一 NeuStatus。照搬压缩包版本会与当前 CLI 输入校验和 report_status() 错误格式冲突。

### 4.3 当前骨架现状

- include/process.h:6-10 定义 READY/RUNNING/STOPPED/TERMINATED。
- include/process.h:13 使用 typedef struct NeuProcess NeuProcess，PCB 对外不透明。
- src/process.c:23-25 有 process_head、next_pid=1、process_count。
- src/process.c:165-207 的 process_create() 分配 PCB，malloc + memcpy 镜像，分配 PID，状态 READY，追加链表。
- src/process.c:102-130 的 process_list() 先安全检查，再打印 PID/STATE/SIZE/NAME。
- src/process.c:133-163 的 process_stop() 只把状态改为 PROCESS_STOPPED，不释放节点和镜像；重复 stop 返回 NEU_OK 并提示。
- src/neuboot.c:24-86 的 neuboot_run() 负责 security_check(run) -> fs_read() -> 镜像校验 -> process_create()；镜像是文件系统的借用指针，process_create() 复制后 NeuBoot 不再持有。
- src/main.c:189-221 已有 run、plist、stop 分支，stop 先经过 parse_pid()。

当前骨架核心是完整的镜像装载链和所有权合同；压缩包核心是真实 Linux 子进程生命周期。两者各有价值，但不能无冲突地直接拼接。

---

## 5. 进程管理应如何设计（建议，不是已确认官方要求）

### 5.1 PCB 字段

建议保留 NeuProcess 不透明封装，并按需扩展：

~~~c
typedef enum ProcessState {
    PROCESS_READY = 0,
    PROCESS_RUNNING,
    PROCESS_STOPPED,
    PROCESS_TERMINATED
} ProcessState;

struct NeuProcess {
    int pid;                 /* NeuMiniOS 内部 ID，用户 stop 使用 */
    int linux_pid;           /* 仅真实 fork/exec 模型使用，模拟模型可为 0 */
    char name[NEU_MAX_NAME_LEN];
    ProcessState state;
    unsigned char *image;    /* 进程自己拥有的一份镜像 */
    size_t image_size;
    int exit_code;           /* 可选：真实子进程退出码 */
    struct NeuProcess *next;
};
~~~

关键点：image 的所有权必须是进程自己；不能保存 fs_read() 返回的借用指针。

### 5.2 状态设计

| 模型 | 创建时 | 运行中 | stop | 自然结束 | 退出清理 |
|---|---|---|---|---|---|
| 当前模拟模型 | PROCESS_READY | 没有真实执行，不建议假装 RUNNING；已装载待运行仍用 READY | PROCESS_STOPPED 或 PROCESS_TERMINATED | 不适用 | 释放镜像/PCB |
| 真实子进程模型 | PROCESS_READY（fork 前） | fork 成功后 PROCESS_RUNNING，可扩展 WAITING | 发信号 -> 回收 -> PROCESS_TERMINATED 并移除 | 回收后移除，或短暂记为 TERMINATED | kill + waitpid + free |

压缩包代码实际只保存字符串 Running/Empty；REVIEW1_QA.md 中描述 New/Ready/Waiting/Terminated 只是讲解，不是完整状态机。应以实际命令和测试覆盖为准，避免增加无要求的状态。

**关键决策：** process_stop() 是把状态改成 STOPPED 但保留记录，还是终止并释放容量？压缩包选后者，当前工程选前者；二者会导致 plist 输出、容量测试和重复 stop 语义完全不同，必须统一。
### 5.3 PID 设计

- 内部 PID 由 NeuMiniOS 单调递增分配，从 1 开始，不复用；stop <pid> 始终使用内部 PID。
- 若采用真实子进程，另存 linux_pid 作为 kill/waitpid 的句柄，不把内核 PID 暴露成用户的主要编号。
- 不应把 Linux PID 当作 stop 参数，否则内核 PID 复用和内部记录会产生歧义。
- 进程自然结束并被回收后，其内部 PID 不应再复用；这与压缩包和当前骨架的思路一致。

### 5.4 进程表、就绪队列与链表

- 当前骨架已经是尾部追加的单链表，这是压缩包数组改链表加分项的方向，不需要再新建另一套链表。
- 建议增加 tail 指针和 process_count，使追加 O(1)、plist 按创建顺序打印；stop/回收时做前驱查找并摘链、free。
- 不要把进程表误称为就绪队列。压缩包没有实现调度器：真实进程是否运行由 Linux 调度器决定，NeuMiniOS 只维护记录。如果没有明确的调度/时间片要求，不需要另建 ready queue。
- 若以后确实要做 NeuMiniOS 自己的调度，应将 PCB 表与就绪队列分开：PCB 节点可有 next，就绪队列可用另一个 next_ready 或单独队列节点，状态迁移时入队/出队；这是新设计，不应从压缩包现有代码臆造。
- 容量建议：确认官方要求前保留当前 NEU_MAX_PROCESSES 常量，不要直接改成 5；若老师明确要求 5，再统一改常量、测试和文档。

### 5.5 run <file> 的镜像所有权和生命周期

当前链路的所有权已比较清楚，建议保持：

~~~text
fs_read(name, &image, &size)
    -> image 是文件系统借出的指针，NeuBoot 不拥有、不 free
neuboot_run()
    -> security_check(run, name)
    -> neu_image_validate(image, size, ...)
    -> process_create(name, image, size, &pid)
         -> malloc(image_size) + memcpy
         -> 进程从此拥有独立副本
    -> 返回后，文件系统即使删除/改名/关闭，进程仍可使用自己的副本
process_stop()/process_shutdown()
    -> free(image); free(PCB)
~~~

如果将来改成真实执行，还必须额外定义执行体从哪来：

- 若执行 NeuMiniOS 自定义镜像，进程模块不能直接 execv() 这堆字节；需要先将镜像导出为 Linux 可执行文件，或明确由谁解释执行 payload。
- 若执行宿主 Linux ELF，则当前 neu_image_validate() 的自定义 NEUB 头格式不适用，需要另一条路径，不能假装同一个 run <file> 同时支持两种格式。
- 如果由进程模块导出临时文件，临时文件生命周期应跟随进程：进程模块负责创建、设置权限、在子进程结束或启动失败时清理；不要在 NeuBoot 和 Process 之间共享可被外部删除的裸路径。
- 如果由 NeuBoot 导出临时文件，应明确导出文件的所有权交给 Process；否则会出现 NeuBoot 清理与进程仍在执行的竞态。
- 任何失败路径（fork 失败、exec 失败、进程表满、内存不足、导出失败）都必须释放 PCB、镜像、临时文件并返回状态码。

---

## 6. 对第三子系统 NeuBoot 的影响

压缩包没有 neuboot.c、neuboot.h 或镜像格式代码。它在 REVIEW1_QA.md Q13 中把 NeuBoot 的作用简化为：NeuBoot will call process_init() at start-up, and the CLI will call process_shutdown() on exit。这只是集成建议，不是完整设计。实际影响如下：

1. 若直接把压缩包 process_run() 接到 CLI 的 run 分支：run 将绕过 neuboot_run()，跳过镜像读取、格式校验和 NeuBoot 的装载职责，第三子系统会名存实亡。
2. 压缩包 run 直接读 test_progs/ 路径：不经过 fs_read()，不依赖内存文件表，也不读取 NeuBoot 的 NEUB 镜像头；它假设宿主文件系统上有可执行的 Linux ELF，与当前文件管理/镜像格式不兼容。
3. 若保留 NeuBoot 作为入口：继续让 neuboot_run() 负责权限 + 读取借用指针 + 校验 + 交接，而 process_create() 负责复制镜像 + 创建 PCB。这是当前工程已经打通的链路，应优先保持。
4. 若要把压缩包真实子进程能力引入当前 NeuBoot 链路：需要新增明确执行阶段，例如由进程模块把已校验镜像交给执行器；但当前 NEUB payload 不是 Linux ELF，不能直接 execv()。必须先确定镜像格式/执行语义，否则会出现校验通过但无法执行，或绕过校验执行裸 ELF 的二选一。
5. 启动/退出顺序：当前 main.c 的顺序是 fs_init -> security_init -> process_init -> neuboot_init，退出反向清理。压缩包只建议启动 process_init、退出 process_shutdown，没有覆盖依赖顺序；集成时应保持当前顺序，并确保真实子进程模型下 process_shutdown() 在 fs_shutdown() 之前完成 kill/reap。
6. 安全边界：NeuBoot 已在 neuboot_run() 中做 security_check(run, filename)。压缩包 process_run() 又重新做（但只是 stub）。若两者都保留，应避免重复或不一致的权限判断；运行权限应由入口 NeuBoot 检查，进程模块不应绕过。

---

## 7. 文件管理、安全、CLI 的额外约束与冲突

### 7.1 Security

当前工程要求：run 需要 SEC_EXEC；plist 需要 SEC_READ；stop 需要 SEC_EXEC；guest 只有读，student 读写执行，admin 额外管理；sys.bin、kernel.bin 是受保护资源，非 admin 不能执行写类操作；当前文档明确 view/run 对受保护文件仍允许，只有写类操作被拒绝。

压缩包只有 security_can_run() stub，且注释写文件被 protect 后只有 root/授权用户可以运行，这与当前工程受保护资源规则可能冲突。不能把压缩包注释直接当成老师要求；需 Lead 对照官方 brief 后决定保护文件是否允许普通用户 run。

无论采用哪种，权限检查应在真正的操作入口执行，不能只在 CLI 做。若将来增加真实进程，停止/启动也应再次确认当前用户权限。
### 7.2 File Management

- 当前 fs_read() 返回借用指针，文件系统修改后失效；进程模块必须在 process_create() 里复制。压缩包 file_export_program() 是路径占位实现，和当前内存文件表无关。
- run <file> 的 file 在当前工程中是内存文件表里的逻辑文件名（1-49 字符），不是宿主路径。压缩包 program_name 是 test_progs/ 下的文件名，且显式拒绝 /。两者对文件名的定义不同。
- 如果引入真实可执行文件，必须明确临时文件的所有权、权限（0700 或更严格）、清理时机和失败路径；不能让进程管理模块直接遍历文件表，也不能让 NeuBoot 和 Process 各自维护一份路径生命周期。
- 压缩包 README 建议从 Disk Image 找到文件 -> 写到 /tmp/neuminios_<name> -> chmod -> execv，但这只是计划，未实现，也没有说明文件系统关闭后临时文件如何处理。

### 7.3 CLI

- 当前 src/main.c 已有 run、plist、stop 三个分支；stop 已负责把字符串解析成正整数，并把非法输入转成 PID must be a positive integer。
- 当前 CLI 使用 report_status() 统一打印 Error: <命令> failed: <状态文本>.；压缩包 process_list() 是 void，process_stop() 返回 0/-1 且自己打印错误，无法直接套用。
- 当前模块约定模块返回状态码、CLI 负责失败文本；压缩包大量在模块内部打印 Usage/Error，两者需要统一，否则会出现重复错误、无法测试状态码或 CLI 误报成功。
- 命令输出和错误文本（大小写、plist 表头、stop 后是否保留记录）没有对齐；若验收依赖精确输出，必须由 Lead 定一份输出合同。
- 压缩包 Mock CLI 的健壮性细节（空行、过多参数、超长输入、EOF）可借鉴，但现有 main.c 已实现大部分。

---

## 8. 建议下一步

### P0：先做决策（必须由 Lead 决定）

1. 执行模型：保留当前模拟装载模型，还是改为真实 Linux 子进程模型。这决定 process_create/process_run、NeuBoot、镜像格式和测试的全部走向。
2. 进程上限：确认官方是否要求 5；若没有明确要求，不要为了压缩包注释把当前 16 改成 5。
3. stop 语义：确认 stop 后是保留 STOPPED 记录，还是立即回收并释放容量。
4. 受保护文件 run 权限：确认受保护文件是否允许普通学生 run。
5. 镜像格式/执行语义：当前 NEUB 是自定格式；压缩包使用 Linux ELF，两者不能不加说明地混用。

### P1：若保留当前模拟模型（改动最小）

- 保持 include/process.h 的 process_create/process_list/process_stop 合同；不引入 pid_t linux_pid、fork/exec。
- 修正 process_stop() 的容量/状态语义（按 Lead 决策）；确保 terminated 进程的镜像最终释放。
- 把链表补齐为带 tail 的 O(1) 追加，并在 stop/清理时正确摘链、free。
- 增加测试：创建/列表/重复 stop/不存在 PID/容量满/镜像深拷贝/关闭释放；保持 make test。
- 不需要修改 NeuBoot 的签名。

### P2：若改为真实子进程模型（跨模块改动）

- 不要直接把压缩包 process.c 覆盖到工程；先设计新接口，例如区分 process_create_from_image() 与 process_start()，或在 PCB 中增加 linux_pid。
- 明确镜像到 Linux 可执行文件的转换/导出策略，以及临时文件所有权和清理。
- 在 Linux/WSL 中编译测试；Windows 原生环境不能验证 fork/exec。
- process_stop() 采用非无限阻塞策略（例如 SIGTERM 后超时 SIGKILL），并处理 waitpid 的 EINTR/ECHILD。
- process_shutdown() 必须先于 fs_shutdown() 完成所有子进程的终止和回收。
- 处理 exec 失败反馈：至少让下一次 plist 能看到退出状态，或通过父子同步让 run 立即返回失败。
- 保持 NeuBoot 仍负责加载/校验；Process 不遍历文件表，不绕过 Security。

### P3：无论选哪种模型

- 把压缩包的 Security/File stub 替换为当前真实模块，禁止 return 1 式占位进入最终版。
- 统一返回状态码和 CLI 错误格式；不要让模块既打印成功、又让 CLI 打印失败。
- 增加真实自动化测试，不要只保留预编译 ELF 和手工演示脚本。
- 对照官方 brief 再确认命令集、进程数、输出格式、AI 使用声明和评分点；当前压缩包只能作为参考，不能作为验收依据。

---

## 9. 资料缺口与不确定点

1. 没有官方 brief/评分表全文：只有 REVIEW1_QA.md 一行评分口径；无法确认 5 个进程、单链表加分、受保护文件 run 权限等是否真为官方要求。
2. 没有课程 starter 或官方目录结构：不能判断当前 NeuMiniOS 的接口是否原本由老师规定；本次只能说明两者不一致。
3. 没有 NeuBoot 实现或镜像格式：压缩包默认执行 Linux ELF，而当前工程有自定义 NEUB 格式；二者不兼容，压缩包没有给出桥接方案。
4. Security/File 只是 stub：没有实际实现权限检查、Disk Image 查找、/tmp 导出和 chmod；这些下一步计划不能当成已完成功能。
5. 没有自动化测试或 Makefile：只有手工 gcc 命令、预编译 ELF 和演示脚本；无法证明在目标评阅环境可重复构建。
6. ELF 未反编译、未在 Windows 执行：只能确认 ELF 头、符号和字符串与源码一致；如需验证二进制行为，应在 WSL/Ubuntu 运行，并注意它是外部来源可执行文件。
7. 压缩包作者身份/版本不明：文档中的学生姓名、团队、日期为空或示例；不能假定它是老师发的，也不能假定它是最终组内版本。
8. process_list/process_stop 输出格式未定义：当前工程和压缩包输出不同；若老师按文本断言评分，需要另行确认。
9. 进程状态没有完整状态机：压缩包代码实际只有 Running/Empty，问答中的 New/Ready/Waiting/Terminated 只是讲解；不应据此臆造评分要求。
10. 就绪队列没有实现：压缩包没有调度器，当前工程也没有。若课程要求调度，应另找官方材料，而不是从压缩包推断。

---

## 10. 本次读取/核对记录

- 已完整读取：AI_USAGE_NOTE.md、main.c、process.c、process.h、README_STUDY_GUIDE.md、REVIEW1_QA.md、test_progs/helloworld.c、test_progs/worker.c。
- 已检查：三个 ELF 的文件类型、ELF class/endian/type/machine、符号表和可打印字符串；未反编译。
- 已核对：工作副本与原 zip 的 SHA-256 一致；解压目录共 11 个普通文件、2 个目录 entry。
- 未修改：D:\operation system\NeuMiniOS\src 和 D:\operation system\NeuMiniOS\include。
- 本报告只基于上述实际文件和当前工程源码/文档；未使用或编造任何未随包提供的课程要求。
