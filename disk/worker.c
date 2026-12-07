/*
 * worker.c -- 演示 plist / stop 用的长驻程序
 *
 * hello 编译出来的 helloworld 一启动就结束，适合演示 "run 能跑程序"，
 * 但它结束得太快，plist 里抓不到、stop 也没东西可停。
 *
 * worker 会先打印一行，然后睡 30 秒。这样就有时间在视频里演示：
 *   $ run worker
 *   worker started (pid 12345)
 *   $ plist
 *   ID   NAME                 STATE     LINUX PID
 *   1    worker               running   12345
 *   $ stop 1
 *   $ plist
 *   No processes running.
 *
 * 用法：
 *   $ run worker
 *
 * 编译（make 会自动做）：
 *   gcc -Wall -Wextra disk/worker.c -o disk/worker
 */

#include <stdio.h>
#include <unistd.h>

int main(void)
{
    printf("worker started (pid %d)\n", (int)getpid());
    fflush(stdout);
    sleep(30);
    printf("worker done\n");
    return 0;
}
