#ifndef NEU_FILE_SYSTEM_H
#define NEU_FILE_SYSTEM_H

#include <stddef.h>

#include "neu_common.h"

/*
 * NeuMiniOS 文件管理（Coursework Guide 文件管理部分）
 *
 *   1. 一整块内存当 Disk Image       -> file_system.c 里的 disk
 *   2. 用链表记录所有文件            -> FileEntry.next
 *   3. 文件内容用动态内存存          -> disk 是 malloc 出来的
 *   4. 每个文件存安全信息            -> is_protected / owner / allowed[]
 *   5. run 时把程序拷到 Linux 上跑    -> 见 process.c
 *
 * FileEntry 放在头文件里，是因为安全子系统要读那四个安全字段来决定放行与否。
 * 写这些字段只有一个入口：fs_protect() / fs_unprotect()，别的模块不要直接改。
 *
 * 函数签名是四个人共用的合同，所以这一版没有改签名，只重写了实现：
 * 内部做法是"删除时把空洞合上"，不再需要"满了再压实"。
 */

typedef struct FileEntry {
    char name[NEU_MAX_NAME_LEN];        /* 文件名，1..49 字节                       */
    unsigned char *data;                /* 指向 Disk Image 里的一段，size==0 时为 NULL */
    size_t size;                        /* 字节数                                   */
    int executable;                     /* 1 = 程序，0 = 数据文件                   */

    /* 每个文件的安全信息（Coursework Guide 文件管理最后一条） */
    int is_protected;                   /* 默认 0：文件一开始都不受保护             */
    char owner[NEU_MAX_NAME_LEN];       /* 谁创建的                                 */
    char allowed[NEU_MAX_ACL][NEU_MAX_NAME_LEN];
    int allowed_count;

    struct FileEntry *next;             /* 链表                                     */
} FileEntry;

/* ---- 生命周期 --------------------------------------------------------- */

/* 建好一块空的 Disk Image。不装载任何文件，装载是 NeuBoot 的事。 */
int fs_init(void);
void fs_shutdown(void);

/* ---- 课业的五条文件命令 ----------------------------------------------- */

int fs_list(void);
int fs_view(const char *name);
int fs_delete(const char *name);
int fs_copy(const char *source, const char *destination);
int fs_rename(const char *old_name, const char *new_name);

/*
 * 借出一个指向文件内容的指针，调用者不能 free。
 * 指针在"文件系统被修改"或"关闭"之后失效。
 */
int fs_read(const char *name, const void **data, size_t *size);

/* ---- 给其他子系统用的接口 --------------------------------------------- */

/* NeuBoot 用：把 Linux 上的一个文件装进 Disk Image。executable 由调用者判断。 */
int fs_add(const char *name, const void *data, size_t size, int executable);

/* 借出一个只读的条目视图；找不到返回 NULL。安全子系统用它读安全字段。 */
const FileEntry *fs_lookup(const char *name);

/* 把 user 加进白名单并标记为受保护（可多次调用加不同的人）。 */
int fs_protect(const char *name, const char *user);

/* 撤销保护并清空白名单（加分项 unprotect 用）。 */
int fs_unprotect(const char *name);

/* NeuBoot 打启动信息用 */
int fs_count(void);
size_t fs_used(void);

#endif
