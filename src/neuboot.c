/*
 * neuboot.c -- NeuBoot 引导器
 *
 * 照 Coursework Guide S10 的五步：
 *   1 Create the Disk Image in memory
 *   2 Load every program and data file from your folder on Linux
 *   3 Add each file to the file list, with its place in memory
 *   4 Set the logged-in user to guest
 *   5 Start the CLI                      <- 第 5 步由 main 的 cli 循环接手
 *
 * 加分项（S17）：boot messages —— 这一版把装载的每个文件、Disk Image 大小
 * 和每一步都打印出来，视频里可以直接拍到。
 *
 * 怎么判断一个文件是程序：读前 4 个字节，是 0x7f 'E' 'L' 'F' 就是 ELF 可执行文件。
 * 作业没有规定方法，这是自选方案；好处是不用看后缀，编译产物一律认得出来。
 */

#include "neuboot.h"
#include "file_system.h"
#include "neu_common.h"
#include "process.h"
#include "security.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int looks_executable(const unsigned char *data, size_t size)
{
    return size >= 4 &&
           data[0] == 0x7f && data[1] == 'E' && data[2] == 'L' && data[3] == 'F';
}

/* 把一个 Linux 文件夹里的普通文件全部装进 Disk Image */
static int load_folder(const char *folder)
{
    DIR *dir;
    struct dirent *entry;

    dir = opendir(folder);
    if (dir == NULL) {
        printf("[BOOT]    warning: cannot open '%s'\n", folder);
        return NEU_OK;                  /* 没有素材也能进系统，只是 list 是空的 */
    }

    while ((entry = readdir(dir)) != NULL) {
        char path[512];
        struct stat info;
        FILE *in;
        unsigned char *buffer;
        size_t got;
        FileEntry *added;
        int status;

        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        snprintf(path, sizeof path, "%s/%s", folder, entry->d_name);

        if (stat(path, &info) != 0 || !S_ISREG(info.st_mode)) {
            continue;                   /* 跳过子目录和链接 */
        }

        in = fopen(path, "rb");
        if (in == NULL) {
            continue;
        }

        buffer = malloc((size_t)info.st_size + 1);
        if (buffer == NULL) {
            fclose(in);
            printf("[BOOT]    warning: out of memory for '%s'\n", entry->d_name);
            continue;
        }

        got = fread(buffer, 1, (size_t)info.st_size, in);
        fclose(in);

        status = fs_add(entry->d_name, buffer, got, looks_executable(buffer, got));
        free(buffer);                   /* 字节已经复制进 Disk Image，缓冲可以还了 */

        if (status != NEU_OK) {
            printf("[BOOT]    warning: '%s' not loaded (%s)\n",
                   entry->d_name, neu_status_string(status));
            continue;
        }

        added = (FileEntry *)fs_lookup(entry->d_name);
        if (added != NULL) {
            printf("[BOOT]    loaded %-16s %6zu bytes  %s\n",
                   added->name, added->size,
                   added->executable ? "program" : "data");
        }
    }

    closedir(dir);
    return NEU_OK;
}

int neuboot_init(const char *folder)
{
    const char *source = (folder != NULL && folder[0] != '\0') ? folder : "disk";
    int status;

    /* ---- 第 1 步：建 Disk Image ---- */
    printf("[BOOT] 1. creating the Disk Image in memory (%d bytes)\n",
           (int)NEU_DISK_SIZE);
    status = fs_init();
    if (status != NEU_OK) {
        printf("[BOOT]    error: %s\n", neu_status_string(status));
        return status;
    }

    /* ---- 第 2、3 步：从 Linux 文件夹装载，并加进文件链表 ---- */
    printf("[BOOT] 2. loading files from '%s'\n", source);
    status = load_folder(source);
    if (status != NEU_OK) {
        return status;
    }
    printf("[BOOT] 3. file list built: %d file(s), %zu of %d bytes used\n",
           fs_count(), fs_used(), (int)NEU_DISK_SIZE);

    /*
     * ---- 第 4 步：Set the logged-in user to guest ----
     *
     * 这里主动调用 security_set_boot_user()，而不是"读一下当前是谁然后打印"。
     * 原因：如果第 4 步只是打印，那么 security_init() 的默认值一改，
     * 引导器就会静默地启动成别的用户，作业 S10 第 4 步等于没实现。
     * 现在这一步是**真的执行了设置动作**，返回值也检查。
     */
    status = security_set_boot_user();
    if (status != NEU_OK) {
        printf("[BOOT]    error: cannot set the boot user (%s)\n",
               neu_status_string(status));
        fs_shutdown();                  /* 第 1 步已经分配了 Disk Image */
        return status;
    }
    printf("[BOOT] 4. logged in as %s\n", security_current_user());

    /* ---- 第 5 步：CLI 由 main 调 ---- */
    printf("[BOOT] 5. starting the CLI\n\n");

    return NEU_OK;
}

void neuboot_shutdown(void)
{
    puts("[BOOT] shutdown.");
    fs_shutdown();
}

/*
 * run <file> 的入口。
 * 顺序：查权限 -> 借字节 -> 交给进程管理 fork + exec。
 * 这里不再自己"校验镜像"：真实执行的是 Linux 上的可执行文件，
 * 能不能跑由 exec 说了算。
 */
int neuboot_run(const char *filename)
{
    const void *image = NULL;
    size_t image_size = 0;
    int pid = 0;
    int status;

    if (filename == NULL || filename[0] == '\0') {
        return NEU_ERR_INVALID;
    }

    status = security_check("run", filename);
    if (status != NEU_OK) {
        return status;
    }

    status = fs_read(filename, &image, &image_size);
    if (status != NEU_OK) {
        return status;
    }

    if (image == NULL || image_size == 0) {
        return NEU_ERR_INVALID;
    }

    status = process_create(filename, image, image_size, &pid);
    if (status != NEU_OK) {
        return status;
    }

    printf("[BOOT] Loaded '%s' as PID %d.\n", filename, pid);
    return NEU_OK;
}
