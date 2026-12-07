/*
 * process.c -- NeuMiniOS 进程管理子系统
 *
 * 照 Coursework Guide S7 / S8 做：
 *
 *   - Manage up to 5 running processes.          -> table[NEU_MAX_PROCESSES]
 *   - Give each process its own unique ID.       -> next_id++
 *   - Start every run as a new child, using fork().  -> 见 process_create()
 *   - Show all running processes with plist.     -> process_list()
 *   - Stop a running process with stop.          -> process_stop()
 *   - Keep the process information in an array.  -> table 是数组（S17 的链表是加分项）
 *
 * run 还带一件文件管理的活（S8 最后一条）：
 *   "copy the program out of the Disk Image into Linux, and set its Linux file
 *    permissions so it can run"
 * 所以顺序是：写 /tmp -> chmod 0700 -> fork -> execl。
 * 漏掉 chmod，exec 会返回 EACCES，程序起不来。
 */

#include "process.h"
#include "neu_common.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    int used;                          /* 这个槽位是否在用              */
    int id;                            /* 用户 stop 时输入的那个 ID     */
    pid_t pid;                         /* Linux 真的 pid                */
    char name[NEU_MAX_NAME_LEN];
    ProcessState state;
} ProcessSlot;

static ProcessSlot table[NEU_MAX_PROCESSES];
static int next_id = 1;
static int process_ready = 0;

/* ------------------------------------------------------------------------- */
/* 内部工具                                                                  */
/* ------------------------------------------------------------------------- */

static void run_path(int id, char *buffer, size_t size)
{
    snprintf(buffer, size, "/tmp/neu_run_%d", id);
}

/*
 * 回收已经自己结束的子进程，把槽位腾出来。
 * 不做这件事，连续 run 五次同一个程序，表就"满"了，但其实一个都没在跑。
 */
static void reap_finished(void)
{
    size_t i;

    for (i = 0; i < (size_t)NEU_MAX_PROCESSES; ++i) {
        int status = 0;
        pid_t result;

        if (!table[i].used) {
            continue;
        }

        result = waitpid(table[i].pid, &status, WNOHANG);
        if (result == table[i].pid) {
            char path[64];

            run_path(table[i].id, path, sizeof path);
            remove(path);               /* 挖出来的程序文件不再需要 */
            table[i].used = 0;
            table[i].state = PROCESS_TERMINATED;
        }
    }
}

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

/* ------------------------------------------------------------------------- */
/* 生命周期                                                                  */
/* ------------------------------------------------------------------------- */

int process_init(void)
{
    memset(table, 0, sizeof table);
    next_id = 1;
    process_ready = 1;
    return NEU_OK;
}

void process_shutdown(void)
{
    size_t i;

    /* 退出时先把还活着的子进程杀掉，避免留下孤儿进程和 /tmp 垃圾 */
    for (i = 0; i < (size_t)NEU_MAX_PROCESSES; ++i) {
        if (!table[i].used) {
            continue;
        }

        kill(table[i].pid, SIGTERM);
        waitpid(table[i].pid, NULL, 0);

        {
            char path[64];

            run_path(table[i].id, path, sizeof path);
            remove(path);
        }

        table[i].used = 0;
    }

    next_id = 1;
    process_ready = 0;
}

/* ------------------------------------------------------------------------- */
/* 对外接口                                                                  */
/* ------------------------------------------------------------------------- */

int process_create(const char *name, const void *image, size_t image_size,
                   int *out_pid)
{
    ProcessSlot *slot = NULL;
    char path[64];
    FILE *out;
    pid_t pid;
    size_t i;
    int id;

    if (!process_ready || name == NULL || name[0] == '\0' ||
        image == NULL || image_size == 0 || out_pid == NULL) {
        return NEU_ERR_INVALID;
    }

    *out_pid = 0;                       /* 失败时不留未初始化的 PID */

    reap_finished();

    for (i = 0; i < (size_t)NEU_MAX_PROCESSES; ++i) {
        if (!table[i].used) {
            slot = &table[i];
            break;
        }
    }
    if (slot == NULL) {
        return NEU_ERR_FULL;
    }

    id = next_id++;
    run_path(id, path, sizeof path);

    /* 1. 把程序从 Disk Image 里拷出来，变成 Linux 上的一个文件 */
    out = fopen(path, "wb");
    if (out == NULL) {
        return NEU_ERR_IO;
    }
    if (fwrite(image, 1, image_size, out) != image_size) {
        fclose(out);
        remove(path);
        return NEU_ERR_IO;
    }
    fclose(out);

    /* 2. 设 Linux 权限，否则 exec 会拒绝执行 */
    if (chmod(path, 0700) != 0) {
        remove(path);
        return NEU_ERR_IO;
    }

    /*
     * fork 之前一定要 flush：子进程会连父进程 stdout 缓冲区一起复制，
     * 不刷新的话提示符或者刚打印的字会重复出现一次。
     */
    fflush(stdout);

    /* 3. 起子进程 */
    pid = fork();
    if (pid < 0) {
        remove(path);
        return NEU_ERR_IO;
    }

    if (pid == 0) {
        /* 子进程：换成那个程序，参数 0 用文件名 */
        execl(path, name, (char *)NULL);
        _exit(127);                     /* 只有 execl 失败才走到这里 */
    }

    /* 4. 父进程登记 */
    slot->used = 1;
    slot->id = id;
    slot->pid = pid;
    slot->state = PROCESS_RUNNING;
    memset(slot->name, 0, sizeof slot->name);
    strncpy(slot->name, name, NEU_MAX_NAME_LEN - 1);

    *out_pid = id;

    /*
     * 5. 给"秒退"的程序留一点时间把输出打完。
     *
     * hello 这种程序 fork 出来几乎立刻结束。如果不在这里等一下，它的
     * "Hello World" 会跑到下一个 $ 提示符后面，看起来像系统坏了；如果
     * 紧跟一条 exit，子进程还会被直接杀掉，输出整个丢掉。
     *
     * 只等约 100 ms：长驻程序（worker）等不到，仍然留在表里，
     * plist / stop 才有东西可以演示。所以效果是——
     *   run helloworld  → Hello World 立刻出现，进程已结束
     *   run worker      → 留在 plist 里，可以 stop
     */
    for (i = 0; i < 10; ++i) {
        int status = 0;
        struct timespec pause;

        if (waitpid(pid, &status, WNOHANG) == pid) {
            remove(path);               /* 已经跑完，抽取出来的文件不再需要 */
            slot->used = 0;
            slot->state = PROCESS_TERMINATED;
            return NEU_OK;
        }

        /* usleep() 在 POSIX 2008 里被移除了，用 nanosleep() 代替 */
        pause.tv_sec = 0;
        pause.tv_nsec = 10 * 1000 * 1000;   /* 10 ms */
        nanosleep(&pause, NULL);
    }

    return NEU_OK;
}

int process_list(void)
{
    size_t i;
    int any = 0;

    if (!process_ready) {
        return NEU_ERR_INVALID;
    }

    reap_finished();

    printf("%-4s %-20s %-9s %s\n", "ID", "NAME", "STATE", "LINUX PID");
    for (i = 0; i < (size_t)NEU_MAX_PROCESSES; ++i) {
        if (!table[i].used) {
            continue;
        }
        printf("%-4d %-20s %-9s %ld\n", table[i].id, table[i].name,
               state_name(table[i].state), (long)table[i].pid);
        any = 1;
    }

    if (!any) {
        puts("No processes running.");
    }

    return NEU_OK;
}

int process_stop(int pid)
{
    size_t i;

    if (!process_ready || pid <= 0) {
        return NEU_ERR_INVALID;
    }

    reap_finished();

    for (i = 0; i < (size_t)NEU_MAX_PROCESSES; ++i) {
        char path[64];

        if (!table[i].used || table[i].id != pid) {
            continue;
        }

        if (kill(table[i].pid, SIGTERM) != 0) {
            return NEU_ERR_NOT_FOUND;
        }
        waitpid(table[i].pid, NULL, 0);  /* 等一下，别留僵尸 */

        run_path(table[i].id, path, sizeof path);
        remove(path);

        table[i].state = PROCESS_STOPPED;
        table[i].used = 0;
        return NEU_OK;
    }

    return NEU_ERR_NOT_FOUND;
}
