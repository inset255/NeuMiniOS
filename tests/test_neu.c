/*
 * NeuMiniOS 模块测试（0.3.0 接口）
 *
 * 全部通过公开头文件驱动，和 CLI 走同一条路径，所以测的就是四个人
 * 各自模块之间的真实合同。
 *
 * 运行：make test        （必须在项目根目录跑，NeuBoot 要找 ./disk）
 *
 * 注意：本文件会真的 fork 子进程（测 run），所以进程相关的测试放在最后，
 * 结束时用 process_shutdown() 把还活着的 worker 全部杀掉。
 */

#include "file_system.h"
#include "neuboot.h"
#include "neu_common.h"
#include "process.h"
#include "security.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks = 0;
static int failures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        ++checks;                                                            \
        if (!(cond)) {                                                       \
            ++failures;                                                      \
            printf("  FAIL 第 %d 行: %s\n", __LINE__, #cond);                \
        }                                                                    \
    } while (0)

#define CHECK_STATUS(expr, expected)                                         \
    do {                                                                     \
        int actual_ = (expr);                                                \
        int wanted_ = (expected);                                            \
        ++checks;                                                            \
        if (actual_ != wanted_) {                                            \
            ++failures;                                                      \
            printf("  FAIL 第 %d 行: %s 返回 %d (%s)，应为 %d (%s)\n",       \
                   __LINE__, #expr, actual_, neu_status_string(actual_),      \
                   wanted_, neu_status_string(wanted_));                     \
        }                                                                    \
    } while (0)

static void section(const char *title)
{
    printf("\n[TEST] %s\n", title);
    fflush(stdout);
}

static void fill_name(char *buffer, size_t length, char filler)
{
    memset(buffer, filler, length - 1);
    buffer[length - 1] = '\0';
}

/* ------------------------------------------------------------------ */
/* 1. NeuBoot 装载：Disk Image 建好了，文件真的从 disk/ 进来了        */
/* ------------------------------------------------------------------ */

static void test_boot_and_image(void)
{
    const FileEntry *entry;

    section("NeuBoot 装载与 Disk Image");

    CHECK(fs_count() >= 3);
    CHECK(fs_used() > 0);
    CHECK(fs_used() <= (size_t)NEU_DISK_SIZE);

    entry = fs_lookup("notes.txt");
    CHECK(entry != NULL);
    if (entry != NULL) {
        CHECK(entry->size > 0);
        CHECK(entry->executable == 0);      /* 数据文件 */
        CHECK(entry->is_protected == 0);    /* S9：文件初始都不受保护 */
        CHECK(entry->data != NULL);
    }

    entry = fs_lookup("helloworld");
    CHECK(entry != NULL);
    if (entry != NULL) {
        CHECK(entry->size > 0);
        CHECK(entry->executable == 1);      /* ELF 被认成程序 */
        CHECK(entry->data != NULL);
    }

    CHECK(fs_lookup("no-such-file") == NULL);
    CHECK(fs_lookup(NULL) == NULL);

    /* 开机就是 guest（S10 第 4 步） */
    CHECK(strcmp(security_current_user(), "guest") == 0);
}

/* ------------------------------------------------------------------ */
/* 2. 文件管理：链表、借出指针、复制/改名/删除                          */
/* ------------------------------------------------------------------ */

static void test_file_system(void)
{
    const void *first = NULL;
    const void *second = NULL;
    size_t first_size = 0;
    size_t second_size = 0;
    char long_name[NEU_MAX_NAME_LEN + 8];
    const FileEntry *entry;
    int before;

    section("文件管理：读与借出指针");

    CHECK_STATUS(fs_read("notes.txt", &first, &first_size), NEU_OK);
    CHECK(first != NULL && first_size > 0);

    CHECK_STATUS(fs_read("no-such-file", &first, &first_size),
                 NEU_ERR_NOT_FOUND);
    CHECK(first == NULL && first_size == 0);

    CHECK_STATUS(fs_read(NULL, &first, &first_size), NEU_ERR_INVALID);
    CHECK_STATUS(fs_read("notes.txt", NULL, &first_size), NEU_ERR_INVALID);
    CHECK_STATUS(fs_read("notes.txt", &first, NULL), NEU_ERR_INVALID);

    fill_name(long_name, sizeof long_name, 'x');
    CHECK_STATUS(fs_read(long_name, &first, &first_size), NEU_ERR_INVALID);
    CHECK_STATUS(fs_view(long_name), NEU_ERR_INVALID);

    section("文件管理：复制必须是深拷贝");

    before = fs_count();
    CHECK_STATUS(fs_copy("notes.txt", "copy1.txt"), NEU_OK);
    CHECK(fs_count() == before + 1);

    CHECK_STATUS(fs_read("notes.txt", &first, &first_size), NEU_OK);
    CHECK_STATUS(fs_read("copy1.txt", &second, &second_size), NEU_OK);
    CHECK(first_size == second_size);
    CHECK(first != second);                 /* 两块不同的内存 */
    CHECK(first_size == 0 || memcmp(first, second, first_size) == 0);

    CHECK_STATUS(fs_copy("notes.txt", "copy1.txt"), NEU_ERR_CONFLICT);
    CHECK_STATUS(fs_copy("notes.txt", "notes.txt"), NEU_ERR_CONFLICT);
    CHECK_STATUS(fs_copy("no-such-file", "x.txt"), NEU_ERR_NOT_FOUND);

    section("文件管理：改名与删除");

    CHECK_STATUS(fs_rename("copy1.txt", "copy2.txt"), NEU_OK);
    CHECK_STATUS(fs_read("copy1.txt", &second, &second_size),
                 NEU_ERR_NOT_FOUND);
    CHECK_STATUS(fs_read("copy2.txt", &second, &second_size), NEU_OK);
    CHECK_STATUS(fs_rename("copy2.txt", "notes.txt"), NEU_ERR_CONFLICT);
    CHECK_STATUS(fs_rename("no-such-file", "other.txt"), NEU_ERR_NOT_FOUND);

    CHECK_STATUS(fs_delete("copy2.txt"), NEU_OK);
    CHECK_STATUS(fs_delete("copy2.txt"), NEU_ERR_NOT_FOUND);
    CHECK_STATUS(fs_delete("no-such-file"), NEU_ERR_NOT_FOUND);
    CHECK_STATUS(fs_delete(NULL), NEU_ERR_INVALID);
    CHECK(fs_count() == before);

    section("文件管理：fs_add 与重复名");

    CHECK_STATUS(fs_add("added.txt", "hello", 5, 0), NEU_OK);
    CHECK_STATUS(fs_add("added.txt", "again", 5, 0), NEU_ERR_CONFLICT);
    entry = fs_lookup("added.txt");
    CHECK(entry != NULL);
    if (entry != NULL) {
        CHECK(entry->size == 5);
        CHECK(entry->executable == 0);
    }
    CHECK_STATUS(fs_delete("added.txt"), NEU_OK);

    CHECK_STATUS(fs_add(NULL, "x", 1, 0), NEU_ERR_INVALID);
    CHECK_STATUS(fs_add("x.txt", NULL, 1, 0), NEU_ERR_INVALID);
    CHECK_STATUS(fs_add(long_name, "x", 1, 0), NEU_ERR_INVALID);
}

/* ------------------------------------------------------------------ */
/* 3. 安全：用户表、login、protect / unprotect、权限判断                */
/* ------------------------------------------------------------------ */

static void test_security(void)
{
    const void *data = NULL;
    size_t size = 0;

    section("安全：登录");

    CHECK_STATUS(security_check("list", NULL), NEU_OK);
    CHECK_STATUS(security_check("plist", NULL), NEU_OK);
    CHECK_STATUS(security_check("stop", NULL), NEU_OK);
    CHECK_STATUS(security_check("view", "notes.txt"), NEU_OK);
    CHECK_STATUS(security_check("view", "no-such-file"), NEU_ERR_NOT_FOUND);
    CHECK_STATUS(security_check("run", "helloworld"), NEU_OK);
    CHECK_STATUS(security_check("run", "notes.txt"), NEU_ERR_INVALID);

    CHECK_STATUS(security_login("root", "wrong"), NEU_ERR_AUTH);
    CHECK(strcmp(security_current_user(), "guest") == 0);   /* 失败不改当前用户 */

    CHECK_STATUS(security_login("nobody", "x"), NEU_ERR_AUTH);
    CHECK(strcmp(security_current_user(), "guest") == 0);

    CHECK_STATUS(security_login(NULL, "x"), NEU_ERR_INVALID);
    CHECK_STATUS(security_login("root", NULL), NEU_ERR_INVALID);

    section("安全：引导阶段显式把会话设成 guest（S10 第 4 步）");

    /* 先真的登进 root，再调引导接口，证明"设置动作"确实生效，
     * 而不是碰巧 security_init() 的默认值就是 guest。 */
    CHECK_STATUS(security_login("root", "root"), NEU_OK);
    CHECK(strcmp(security_current_user(), "root") == 0);

    CHECK_STATUS(security_set_boot_user(), NEU_OK);
    CHECK(strcmp(security_current_user(), "guest") == 0);

    section("安全：guest 不能用 protect");

    CHECK_STATUS(security_protect("notes.txt", "alice"), NEU_ERR_PERMISSION);
    CHECK_STATUS(security_unprotect("notes.txt"), NEU_ERR_PERMISSION);

    section("安全：root 保护文件后按白名单放行");

    CHECK_STATUS(security_login("root", "root"), NEU_OK);
    CHECK(strcmp(security_current_user(), "root") == 0);

    CHECK_STATUS(security_protect("notes.txt", "alice"), NEU_OK);
    CHECK_STATUS(security_protect("notes.txt", "alice"), NEU_OK); /* 重复不报错 */

    CHECK_STATUS(security_check("view", "notes.txt"), NEU_OK);    /* root 永远行 */

    CHECK_STATUS(security_login("guest", "guest"), NEU_OK);
    CHECK_STATUS(security_check("view", "notes.txt"), NEU_ERR_PERMISSION);
    CHECK_STATUS(fs_view("notes.txt"), NEU_ERR_PERMISSION);
    CHECK_STATUS(fs_read("notes.txt", &data, &size), NEU_OK);     /* 内部接口不查权限 */

    CHECK_STATUS(security_login("alice", "1234"), NEU_OK);
    CHECK_STATUS(security_check("view", "notes.txt"), NEU_OK);
    CHECK_STATUS(fs_view("notes.txt"), NEU_OK);

    section("安全：受保护文件复制后仍然受保护");

    CHECK_STATUS(security_login("alice", "1234"), NEU_OK);
    CHECK_STATUS(fs_copy("notes.txt", "protected-copy.txt"), NEU_OK);
    CHECK_STATUS(security_login("guest", "guest"), NEU_OK);
    CHECK_STATUS(fs_view("protected-copy.txt"), NEU_ERR_PERMISSION);
    CHECK_STATUS(fs_delete("protected-copy.txt"), NEU_ERR_PERMISSION);

    section("安全：root unprotect 之后所有人可读");

    CHECK_STATUS(security_login("root", "root"), NEU_OK);
    CHECK_STATUS(security_unprotect("notes.txt"), NEU_OK);
    CHECK_STATUS(security_login("guest", "guest"), NEU_OK);
    CHECK_STATUS(fs_view("notes.txt"), NEU_OK);

    section("安全：非 root 对 protect/unprotect 一律拒绝（不泄漏文件是否存在）");

    /* 当前用户是 guest：即使文件不存在，也先报"权限不足"，
     * 而不是"找不到"。这样非 root 无法拿它探测文件系统里有什么。 */
    CHECK_STATUS(security_protect("no-such-file", "alice"),
                 NEU_ERR_PERMISSION);
    CHECK_STATUS(security_unprotect("no-such-file"), NEU_ERR_PERMISSION);

    section("安全：root 对不存在的文件报 not found");

    CHECK_STATUS(security_login("root", "root"), NEU_OK);
    CHECK_STATUS(security_unprotect("no-such-file"), NEU_ERR_NOT_FOUND);
    CHECK_STATUS(security_protect("no-such-file", "alice"), NEU_ERR_NOT_FOUND);
    CHECK_STATUS(security_login("guest", "guest"), NEU_OK);
}

/* ------------------------------------------------------------------ */
/* 4. 进程：fork + exec、5 个上限、stop                                */
/* ------------------------------------------------------------------ */

static void test_process(void)
{
    const void *image = NULL;
    size_t image_size = 0;
    int pid = 0;
    int i;

    section("进程：错误路径");

    CHECK_STATUS(process_list(), NEU_OK);
    CHECK_STATUS(process_stop(0), NEU_ERR_INVALID);
    CHECK_STATUS(process_stop(-1), NEU_ERR_INVALID);
    CHECK_STATUS(process_stop(9999), NEU_ERR_NOT_FOUND);

    CHECK_STATUS(neuboot_run(NULL), NEU_ERR_INVALID);
    CHECK_STATUS(neuboot_run(""), NEU_ERR_INVALID);
    CHECK_STATUS(neuboot_run("no-such-file"), NEU_ERR_NOT_FOUND);
    CHECK_STATUS(neuboot_run("notes.txt"), NEU_ERR_INVALID);  /* 数据文件不能 run */

    section("进程：run 一个会立刻结束的程序");

    CHECK_STATUS(neuboot_run("helloworld"), NEU_OK);
    CHECK_STATUS(process_list(), NEU_OK);   /* 已回收，表是空的 */

    section("进程：创建长驻进程并 stop");

    CHECK_STATUS(fs_read("worker", &image, &image_size), NEU_OK);
    CHECK_STATUS(process_create(NULL, image, image_size, &pid),
                 NEU_ERR_INVALID);
    CHECK_STATUS(process_create("worker", NULL, image_size, &pid),
                 NEU_ERR_INVALID);
    CHECK_STATUS(process_create("worker", image, 0, &pid), NEU_ERR_INVALID);
    CHECK_STATUS(process_create("worker", image, image_size, NULL),
                 NEU_ERR_INVALID);

    pid = -1;
    CHECK_STATUS(process_create("worker", image, image_size, &pid), NEU_OK);
    CHECK(pid > 0);
    CHECK_STATUS(process_list(), NEU_OK);

    CHECK_STATUS(process_stop(pid), NEU_OK);
    CHECK_STATUS(process_stop(pid), NEU_ERR_NOT_FOUND);

    section("进程：最多 5 个");

    for (i = 0; i < NEU_MAX_PROCESSES; ++i) {
        CHECK_STATUS(process_create("worker", image, image_size, &pid), NEU_OK);
    }
    CHECK_STATUS(process_create("worker", image, image_size, &pid),
                 NEU_ERR_FULL);

    /* 杀掉所有还活着的子进程，避免留下孤儿 */
    process_shutdown();
    CHECK_STATUS(process_init(), NEU_OK);
}

/* ------------------------------------------------------------------ */

int main(void)
{
    printf("NeuMiniOS 模块测试（版本 %s）\n", NEU_VERSION);

    /* 和 main.c 一样的启动顺序：security -> process -> neuboot(装载) */
    if (security_init() != NEU_OK) {
        fputs("初始化 security 失败\n", stderr);
        return EXIT_FAILURE;
    }
    if (process_init() != NEU_OK) {
        fputs("初始化 process 失败\n", stderr);
        return EXIT_FAILURE;
    }
    if (neuboot_init("disk") != NEU_OK) {
        fputs("初始化 NeuBoot 失败（是不是没在项目根目录跑？）\n", stderr);
        return EXIT_FAILURE;
    }

    test_boot_and_image();
    test_file_system();
    test_security();
    test_process();

    neuboot_shutdown();
    process_shutdown();
    security_shutdown();

    printf("\n%d 项检查，%d 个失败。\n", checks, failures);
    if (failures != 0) {
        puts("TEST RESULT: FAIL");
        return EXIT_FAILURE;
    }
    puts("TEST RESULT: PASS");
    return EXIT_SUCCESS;
}
