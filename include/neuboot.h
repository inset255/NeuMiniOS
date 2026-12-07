#ifndef NEU_BOOT_H
#define NEU_BOOT_H

/*
 * NeuBoot 引导器（Coursework Guide S10）
 *
 * 它按这个顺序把系统起起来：
 *   1 Create the Disk Image in memory
 *   2 Load every program and data file from your folder on Linux
 *   3 Add each file to the file list, with its place in memory
 *   4 Set the logged-in user to guest
 *   5 Start the CLI            <- 第 5 步由 main 调 cli 主循环完成
 *
 * 所以 main 不再自己调 fs_init()：装载文件是引导器的职责，
 * neu_boot_init() 内部会建 Disk Image 并装载。
 *
 * run <file> 走 neuboot_run()：先问安全能不能 run，再向文件系统借字节，
 * 最后交给进程管理去 fork + exec。
 */

int neuboot_init(const char *folder);
void neuboot_shutdown(void);

int neuboot_run(const char *filename);

#endif
