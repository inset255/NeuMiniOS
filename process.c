/*
 * process.c -- NeuMiniOS 进程管理子系统（Process Management）
 *
 * 负责人：组员 1（Process Management，对应 docs/MODULES.md）
 * 接口合同：include/process.h（全组统一，函数签名不改）
 *
 * 对外提供 5 个函数，由其他模块调用：
 *   process_init()       main 启动时调用：清空进程表
 *   process_create()     NeuBoot 的 neuboot_run() 调用：真正执行 run 命令
 *   process_list()       CLI 的 plist 命令调用
 *   process_stop(id)     CLI 的 stop <id> 命令调用
 *   process_shutdown()   main 退出时调用：停掉所有还活着的子进程并清理 /tmp
 *
 * 照 Coursework Guide S7 / S8 实现：
 *   - Manage up to 5 running processes.            -> process_table[NEU_MAX_PROCESSES]
 *   - Give each process its own unique ID.         -> next_id 只增不减
 *   - Start every run as a new child, using fork() -> process_create()
 *   - Show all running processes with plist.       -> process_list()
 *   - Stop a running process with stop.            -> process_stop()
 *   - Keep the process information in an array.    -> 数组（链表是 S17 加分项）
 *   - S8：把程序从 Disk Image 拷到 Linux，并设置权限让它能运行
 *                                                  -> export_program()：写 /tmp + chmod 0700
 *
 * 全组约定（docs/INTERFACES.md）：
 *   - 模块只返回 neu_common.h 里的状态码，不向 stderr 打印错误文本；
 *     错误文本由 CLI 调用 neu_status_string() 统一输出。
 *   - 成功信息可以由模块自己打印（本模块用 "[PROC]" 开头）。
 *   - 注意：接口参数名 "pid" 指的是 NeuMiniOS 内部 ID（1, 2, 3 ...），
 *     Linux 内核分配的真实进程号保存在 linux_pid 字段里。
 */

/* Makefile 已用 -D_POSIX_C_SOURCE=200809L 打开 POSIX 函数（fork/kill/nanosleep）。
 * 这里再加保护宏，确保单独用 gcc -std=c11 编译此文件时也不会报 implicit declaration。 */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "process.h"
#include "neu_common.h"

#include <signal.h>     /* kill, SIGTERM, SIGKILL */
#include <stdio.h>      /* printf, puts, fopen, fwrite, fclose, remove */
#include <string.h>     /* strlen, strcpy */
#include <sys/stat.h>   /* chmod */
#include <sys/types.h>  /* pid_t */
#include <sys/wait.h>   /* waitpid, WNOHANG, WIFEXITED, WIFSIGNALED */
#include <time.h>       /* nanosleep */
#include <unistd.h>     /* fork, execl, _exit */

#define TEMP_PATH_LEN    64    /* "/tmp/neu_run_<id>" 足够放下 */
#define START_WAIT_STEPS 10    /* run 后最多轮询 10 次 x 10ms = 100ms，让秒退程序先输出并回收 */
#define STOP_WAIT_STEPS  10    /* stop 时最多等 10 次 x 100ms = 1 秒，超时升级 SIGKILL */

/*
 * Process：单个进程的控制块（简化版 PCB，Process Control Block）
 * 课件 L1 的 PCB 包含：进程号、状态、程序计数器、寄存器、内存和资源信息。
 * 程序计数器和寄存器由 Linux 内核在上下文切换时维护，NeuMiniOS 只记录自己需要的字段。
 *
 * 结构体与进程表均隐藏在 process.c 内部（static），不暴露给其他模块：
 * 后续若升级为单链表（加分项），只需修改本文件，CLI 与 NeuBoot 无需改动。
 */
typedef struct Process {
    int is_active;                    /* 1 = 槽位在用；0 = 空槽位 */
    int id;                           /* NeuMiniOS 内部 ID，用户 stop 时输入的数字 */
    pid_t linux_pid;                  /* Linux 内核分配的真实进程号（fork 的返回值） */
    char name[NEU_MAX_NAME_LEN];      /* 程序名，例如 "helloworld" */
    ProcessState state;               /* 进程状态，枚举定义在 include/process.h */
    char exec_path[TEMP_PATH_LEN];    /* 从 Disk Image 导出的 Linux 临时文件路径 */
} Process;

static Process process_table[NEU_MAX_PROCESSES];   /* 下标 0 ~ 4 */
static int next_id = 1;                            /* 下一个要分配的内部 ID */
static int process_ready = 0;                      /* process_init 之后为 1 */


/* ========================================================================= */
/* 第一部分：内部辅助函数（static = 仅本文件可见）                            */
/* ========================================================================= */

/* 把一个槽位恢复为空状态 */
static void clear_slot(int slot)
{
    process_table[slot].is_active = 0;
    process_table[slot].id = 0;
    process_table[slot].linux_pid = 0;
    process_table[slot].name[0] = '\0';
    process_table[slot].state = PROCESS_TERMINATED;
    process_table[slot].exec_path[0] = '\0';
}

/* 找一个空槽位：找到返回下标 0 ~ NEU_MAX_PROCESSES-1，满则返回 -1 */
static int find_free_slot(void)
{
    int i;
    for (i = 0; i < NEU_MAX_PROCESSES; i++) {
        if (process_table[i].is_active == 0) {
            return i;
        }
    }
    return -1;
}

/* 按 NeuMiniOS 内部 ID 查找槽位（给 stop 用），找不到返回 -1 */
static int find_slot_by_id(int id)
{
    int i;
    for (i = 0; i < NEU_MAX_PROCESSES; i++) {
        if (process_table[i].is_active == 1 && process_table[i].id == id) {
            return i;
        }
    }
    return -1;
}

/* 按 Linux PID 查找槽位（waitpid 返回 Linux PID），找不到返回 -1 */
static int find_slot_by_pid(pid_t pid)
{
    int i;
    for (i = 0; i < NEU_MAX_PROCESSES; i++) {
        if (process_table[i].is_active == 1 && process_table[i].linux_pid == pid) {
            return i;
        }
    }
    return -1;
}

/* 统计当前正在使用的槽位数 */
static int count_active(void)
{
    int i;
    int count = 0;
    for (i = 0; i < NEU_MAX_PROCESSES; i++) {
        if (process_table[i].is_active == 1) {
            count++;
        }
    }
    return count;
}

/* 把枚举状态翻译成文本，供 plist 打印 */
static const char *state_name(ProcessState state)
{
    switch (state) {
    case PROCESS_READY:
        return "ready";
    case PROCESS_RUNNING:
        return "running";
    case PROCESS_STOPPED:
        return "stopped";
    case PROCESS_TERMINATED:
        return "terminated";
    default:
        return "unknown";
    }
}

/* 暂停若干毫秒。POSIX 2008 移除了 usleep()，因此使用标准 POSIX 的 nanosleep()。 */
static void sleep_ms(long ms)
{
    struct timespec delay;
    delay.tv_sec = ms / 1000;
    delay.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&delay, NULL);
}

/* 根据 waitpid 得到的 status，打印子进程退出原因 */
static void print_exit_reason(int status)
{
    if (WIFEXITED(status)) {
        printf("exited with code %d", WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        printf("terminated by signal %d", WTERMSIG(status));
        if (WTERMSIG(status) == SIGTERM) {
            printf(" (SIGTERM)");
        } else if (WTERMSIG(status) == SIGKILL) {
            printf(" (SIGKILL)");
        }
    } else {
        printf("ended");
    }
}

/* 删除该进程的临时程序文件，并清空槽位 */
static void release_slot(int slot)
{
    if (process_table[slot].exec_path[0] != '\0') {
        remove(process_table[slot].exec_path);
    }
    clear_slot(slot);
}

/*
 * 【Coursework Guide S8：将程序从 Disk Image 导出到 Linux 并设置可执行权限】
 * image 是 neuboot_run() 通过 fs_read() 借出的只读字节指针，此处仅读取一次，不长期保存。
 * 顺序：fopen("wb") -> fwrite -> fclose -> chmod(0700)。
 * 不加 chmod(0700)，新文件缺少执行位（x），后续 execl() 会因 EACCES 失败。
 * 任一步失败都清理半成品文件并返回 -1。
 */
static int export_program(const char *path, const void *image, size_t image_size)
{
    FILE *out;

    out = fopen(path, "wb");
    if (out == NULL) {
        return -1;
    }
    if (fwrite(image, 1, image_size, out) != image_size) {
        fclose(out);
        remove(path);
        return -1;
    }
    if (fclose(out) != 0) {
        remove(path);
        return -1;
    }
    if (chmod(path, 0700) == -1) {
        remove(path);
        return -1;
    }
    return 0;
}

/*
 * 非阻塞回收已自然结束的子进程，防止僵尸进程（Zombie）并释放槽位。
 * waitpid(-1, &status, WNOHANG)：
 *   -1       回收任意已结束的子进程
 *   WNOHANG  若没有已结束的子进程立刻返回 0，不阻塞 CLI
 */
static void reap_finished(void)
{
    int status;
    pid_t pid;
    int slot;

    while (1) {
        pid = waitpid(-1, &status, WNOHANG);
        if (pid <= 0) {
            break;
        }

        slot = find_slot_by_pid(pid);
        if (slot != -1) {
            release_slot(slot);
        }
    }
}

/*
 * 终止并回收一个子进程（stop 和 shutdown 共用）：
 *   1. 发送 SIGTERM 请求程序优雅退出
 *   2. 最多等 1 秒（每 100ms 用 WNOHANG 检查一次）
 *   3. 若程序忽略 SIGTERM 仍未退出，则发 SIGKILL 强制结束并阻塞回收
 * 成功返回 0，*status 写入退出状态；失败返回 -1。
 */
static int terminate_child(pid_t pid, int *status)
{
    int step;
    pid_t result;

    if (kill(pid, SIGTERM) == -1) {
        return -1;
    }

    for (step = 0; step < STOP_WAIT_STEPS; step++) {
        result = waitpid(pid, status, WNOHANG);
        if (result == pid) {
            return 0;
        }
        if (result == -1) {
            return -1;
        }
        sleep_ms(100);
    }

    /* 超时未退出：发送无法被捕获或忽略的 SIGKILL */
    if (kill(pid, SIGKILL) == -1) {
        return -1;
    }
    if (waitpid(pid, status, 0) == -1) {
        return -1;
    }
    return 0;
}


/* ========================================================================= */
/* 第二部分：生命周期                                                         */
/* ========================================================================= */

/* main 启动时调用：清空 5 个槽位，内部 ID 从 1 开始 */
int process_init(void)
{
    int i;
    for (i = 0; i < NEU_MAX_PROCESSES; i++) {
        clear_slot(i);
    }
    next_id = 1;
    process_ready = 1;
    return NEU_OK;
}

/* main 退出时调用：终止所有仍在运行的子进程，删除 /tmp/neu_run_* 临时文件 */
void process_shutdown(void)
{
    int i;
    int status;

    if (!process_ready) {
        return;
    }

    reap_finished();

    for (i = 0; i < NEU_MAX_PROCESSES; i++) {
        if (process_table[i].is_active == 1) {
            terminate_child(process_table[i].linux_pid, &status);
            release_slot(i);
        }
    }

    next_id = 1;
    process_ready = 0;
}


/* ========================================================================= */
/* 第三部分：对外接口                                                         */
/* ========================================================================= */

/*
 * run <file> 的执行入口（由 neuboot_run 在完成权限校验与 fs_read 后调用）：
 *   1. 校验参数（超长文件名返回 NEU_ERR_INVALID，不截断）
 *   2. 回收已结束的子进程，释放可用槽位
 *   3. 查找空槽位（上限 5，满则返回 NEU_ERR_FULL）
 *   4. 导出字节到 /tmp/neu_run_<id> 并 chmod 0700
 *   5. fflush(stdout) 后 fork()：子进程 execl()，父进程登记进程表
 *   6. 短暂轮询最多 100ms：秒退程序（如 helloworld）立刻输出并回收；
 *      长驻程序（如 worker）保留在表中，供 plist / stop 操作
 */
int process_create(const char *name, const void *image, size_t image_size,
                   int *out_pid)
{
    char path[TEMP_PATH_LEN];
    int slot;
    int id;
    int step;
    int status;
    pid_t pid;

    if (out_pid == NULL) {
        return NEU_ERR_INVALID;
    }
    *out_pid = 0;                            /* 失败时不留未初始化的值 */

    if (!process_ready || name == NULL || name[0] == '\0' ||
        image == NULL || image_size == 0) {
        return NEU_ERR_INVALID;
    }
    if (strlen(name) >= NEU_MAX_NAME_LEN) {
        return NEU_ERR_INVALID;
    }

    reap_finished();

    slot = find_free_slot();
    if (slot == -1) {
        return NEU_ERR_FULL;
    }

    id = next_id;
    snprintf(path, sizeof(path), "/tmp/neu_run_%d", id);
    if (export_program(path, image, image_size) != 0) {
        return NEU_ERR_IO;
    }

    /* fork 前刷新标准输出，避免父进程缓冲区的残留内容在子进程中重复打印 */
    fflush(stdout);

    pid = fork();
    if (pid == -1) {
        remove(path);
        return NEU_ERR_IO;
    }

    if (pid == 0) {
        /* 子进程：替换为目标程序，argv[0] 设为程序名；成功则永不返回 */
        execl(path, name, (char *)NULL);
        /* 仅 execl 失败才执行到这里；用 _exit 避免重复刷新父进程缓冲区 */
        _exit(127);
    }

    /* 父进程：登记进进程表，仅在 fork 成功后才递增 next_id */
    process_table[slot].is_active = 1;
    process_table[slot].id = id;
    process_table[slot].linux_pid = pid;
    strcpy(process_table[slot].name, name);
    process_table[slot].state = PROCESS_RUNNING;
    strcpy(process_table[slot].exec_path, path);

    next_id++;
    *out_pid = id;

    /* 给短命程序（如 helloworld）最多 100ms 输出并结束，避免输出错位或残留临时文件 */
    for (step = 0; step < START_WAIT_STEPS; step++) {
        if (waitpid(pid, &status, WNOHANG) == pid) {
            release_slot(slot);
            return NEU_OK;
        }
        sleep_ms(10);
    }

    return NEU_OK;
}

/* plist：先回收已结束的子进程，再打印运行中的进程表 */
int process_list(void)
{
    int i;
    int active;

    if (!process_ready) {
        return NEU_ERR_INVALID;
    }

    reap_finished();
    active = count_active();

    printf("%-4s %-20s %-9s %s\n", "ID", "NAME", "STATE", "LINUX PID");
    if (active == 0) {
        puts("No processes running.");
        return NEU_OK;
    }

    for (i = 0; i < NEU_MAX_PROCESSES; i++) {
        if (process_table[i].is_active == 1) {
            printf("%-4d %-20s %-9s %ld\n",
                   process_table[i].id,
                   process_table[i].name,
                   state_name(process_table[i].state),
                   (long)process_table[i].linux_pid);
        }
    }
    return NEU_OK;
}

/* stop <id>：按内部 ID 终止对应子进程，回收资源，删除临时文件并释放槽位 */
int process_stop(int pid)
{
    int id = pid;
    int slot;
    int status;
    pid_t linux_pid;

    if (!process_ready || id <= 0) {
        return NEU_ERR_INVALID;
    }

    reap_finished();

    slot = find_slot_by_id(id);
    if (slot == -1) {
        return NEU_ERR_NOT_FOUND;
    }

    linux_pid = process_table[slot].linux_pid;
    if (terminate_child(linux_pid, &status) != 0) {
        return NEU_ERR_IO;
    }

    process_table[slot].state = PROCESS_STOPPED;
    printf("[PROC] Stopped process %d (%s, Linux PID %ld): ",
           id, process_table[slot].name, (long)linux_pid);
    print_exit_reason(status);
    printf(".\n");

    release_slot(slot);
    return NEU_OK;
}
