#ifndef NEU_PROCESS_H
#define NEU_PROCESS_H

#include <stddef.h>

#include "neu_common.h"

/*
 * NeuMiniOS 进程管理（Coursework Guide S7）
 *
 *   run <file>   每条 run 都用 fork() 起一个子进程，子进程 exec 那个程序
 *   plist        列出正在跑的进程
 *   stop <id>    停掉一个进程
 *   进程信息放在数组里，上限 5 个，每个有唯一 ID
 */

typedef enum ProcessState {
    PROCESS_READY = 0,
    PROCESS_RUNNING,
    PROCESS_STOPPED,
    PROCESS_TERMINATED
} ProcessState;

int process_init(void);
void process_shutdown(void);

int process_list(void);
int process_stop(int pid);

/*
 * 用一段已经在内存里的程序字节创建一个进程：
 *   1. 把字节写到 /tmp/neu_run_<id>
 *   2. chmod 0700，否则 exec 会因为缺 x 位失败
 *   3. fork()，子进程 execl() 成那个程序
 *   4. 父进程把 id / Linux pid / 名字记进表里，通过 out_pid 返回 id
 *
 * image 是借用指针，本函数返回后调用者可以随意处置；进程不需要长期保存它。
 * 失败时不会把未初始化的 PID 写进 *out_pid。
 */
int process_create(const char *name, const void *image, size_t image_size,
                   int *out_pid);

#endif
