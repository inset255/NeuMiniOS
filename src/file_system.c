/*
 * file_system.c -- NeuMiniOS 文件管理子系统
 *
 * 按 Coursework Guide 里文件管理那五条来：
 *
 *   1. 一整块内存当 Disk Image
 *        -> disk 指向 malloc 出来的 NEU_DISK_SIZE 字节
 *   2. 用链表记录所有文件
 *        -> FileEntry.next 串起来，files 是表头
 *   3. 每个文件的内容用动态内存存
 *        -> 文件节点用 malloc，内容按顺序排在 disk 里
 *   4. 每个文件存安全信息
 *        -> is_protected / owner / allowed[]，只有 fs_protect 会写
 *   5. run 时把程序从 Disk Image 拷到 Linux
 *        -> 这一条在 process.c 里，这边只负责把字节借出去
 *
 * 分配的做法：
 *   文件从 disk 的开头往后排，used 记住已经用掉多少。
 *   删除文件时立刻把后面的文件往前挪，把空洞合上，所以 used 永远是真实占用。
 *   这样就不需要"空间不够再压实"那一套临时缓冲，代价是 delete 要做一次
 *   memmove；整个 Disk Image 才 64KB，这点开销无所谓。
 */

#include "file_system.h"
#include "neu_common.h"
#include "security.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Disk Image：一整块内存，所有文件的内容都住在里面 */
static unsigned char *disk = NULL;
static size_t used = 0;

/* 文件链表，files 指向第一个文件 */
static FileEntry *files = NULL;

static int ready = 0;

/* ------------------------------------------------------------------------- */
/* 几个小工具                                                                */
/* ------------------------------------------------------------------------- */

/* 文件名 1..NEU_MAX_NAME_LEN-1 字节，太长直接拒绝，不做截断 */
static int valid_name(const char *name)
{
    size_t length;

    if (name == NULL) {
        return 0;
    }

    length = strlen(name);
    return length > 0 && length < (size_t)NEU_MAX_NAME_LEN;
}

/* strncpy 不保证结尾有 '\0'，所以统一走这个函数 */
static void copy_name(char *destination, const char *source)
{
    strncpy(destination, source, NEU_MAX_NAME_LEN - 1);
    destination[NEU_MAX_NAME_LEN - 1] = '\0';
}

static FileEntry *find_file(const char *name)
{
    FileEntry *entry;

    for (entry = files; entry != NULL; entry = entry->next) {
        if (strcmp(entry->name, name) == 0) {
            return entry;
        }
    }

    return NULL;
}

/* 文件内容在 disk 里的起始位置 */
static size_t offset_of(const FileEntry *entry)
{
    return (size_t)(entry->data - disk);
}

/* 全是可打印字符（换行、回车、制表符除外）就算文本 */
static int is_text(const unsigned char *data, size_t size)
{
    size_t i;

    for (i = 0; i < size; ++i) {
        unsigned char c = data[i];

        if (c == '\n' || c == '\r' || c == '\t') {
            continue;
        }
        if (c < 0x20 || c > 0x7e) {
            return 0;
        }
    }

    return 1;
}

/* ------------------------------------------------------------------------- */
/* 生命周期                                                                  */
/* ------------------------------------------------------------------------- */

int fs_init(void)
{
    if (ready) {
        fs_shutdown();                  /* 重复初始化时先收拾干净 */
    }

    disk = malloc(NEU_DISK_SIZE);
    if (disk == NULL) {
        return NEU_ERR_NOMEM;
    }

    used = 0;
    files = NULL;
    ready = 1;
    return NEU_OK;
}

void fs_shutdown(void)
{
    FileEntry *entry = files;

    while (entry != NULL) {
        FileEntry *next = entry->next;
        free(entry);
        entry = next;
    }

    files = NULL;
    free(disk);
    disk = NULL;
    used = 0;
    ready = 0;
}

/* ------------------------------------------------------------------------- */
/* 建文件、查文件                                                            */
/* ------------------------------------------------------------------------- */

int fs_add(const char *name, const void *data, size_t size, int executable)
{
    FileEntry *entry;
    FileEntry *tail;
    unsigned char *where = NULL;

    if (!ready) {
        return NEU_ERR_INVALID;
    }
    if (!valid_name(name)) {
        return NEU_ERR_INVALID;
    }
    if (size > 0 && data == NULL) {
        return NEU_ERR_INVALID;
    }
    if (find_file(name) != NULL) {
        return NEU_ERR_CONFLICT;
    }

    /*
     * 剩下的空间不够就直接说满了。
     * 这里不用再压实：delete 已经把空洞合上，used 后面没有洞。
     */
    if (size > NEU_DISK_SIZE - used) {
        return NEU_ERR_FULL;
    }

    entry = malloc(sizeof *entry);
    if (entry == NULL) {
        return NEU_ERR_NOMEM;
    }

    memset(entry, 0, sizeof *entry);
    copy_name(entry->name, name);

    if (size > 0) {
        where = disk + used;
        memcpy(where, data, size);
        used += size;
    }

    entry->data = where;                /* 空文件的 data 是 NULL */
    entry->size = size;
    entry->executable = executable ? 1 : 0;
    copy_name(entry->owner, security_current_user());

    /* 接到链表末尾，这样 list 的顺序就是装载的顺序 */
    if (files == NULL) {
        files = entry;
    } else {
        for (tail = files; tail->next != NULL; tail = tail->next) {
            /* 走到最后一个 */
        }
        tail->next = entry;
    }

    return NEU_OK;
}

const FileEntry *fs_lookup(const char *name)
{
    if (!ready || !valid_name(name)) {
        return NULL;
    }

    return find_file(name);
}

int fs_count(void)
{
    int count = 0;
    FileEntry *entry;

    for (entry = files; entry != NULL; entry = entry->next) {
        ++count;
    }

    return count;
}

size_t fs_used(void)
{
    return used;
}

/* ------------------------------------------------------------------------- */
/* 五条文件命令                                                              */
/* ------------------------------------------------------------------------- */

int fs_list(void)
{
    FileEntry *entry;
    int status;

    if (!ready) {
        return NEU_ERR_INVALID;
    }

    status = security_check("list", NULL);
    if (status != NEU_OK) {
        return status;
    }

    if (files == NULL) {
        puts("(no files)");
        return NEU_OK;
    }

    printf("%-24s %8s  %s\n", "NAME", "SIZE", "TYPE");
    for (entry = files; entry != NULL; entry = entry->next) {
        printf("%-24s %8zu  %s%s\n", entry->name, entry->size,
               entry->executable ? "program" : "data",
               entry->is_protected ? "  (protected)" : "");
    }

    /* 顺手报一下占用：课件里"跟踪已用/剩余空间"就是这个意思 */
    printf("\n%d file(s), %zu of %d bytes used.\n",
           fs_count(), used, (int)NEU_DISK_SIZE);

    return NEU_OK;
}

int fs_view(const char *name)
{
    const FileEntry *entry;
    int status;

    if (!ready) {
        return NEU_ERR_INVALID;
    }
    if (!valid_name(name)) {
        return NEU_ERR_INVALID;
    }

    status = security_check("view", name);
    if (status != NEU_OK) {
        return status;
    }

    entry = find_file(name);
    if (entry == NULL) {
        return NEU_ERR_NOT_FOUND;
    }

    if (entry->size == 0) {
        puts("(empty file)");
        return NEU_OK;
    }

    /*
     * 课件说 NeuMiniOS 的文件都是文本，所以只按文本打印。
     * 万一装进来的是可执行程序，就报一句大小，免得把终端刷成乱码。
     */
    if (!is_text(entry->data, entry->size)) {
        printf("(binary file, %zu bytes)\n", entry->size);
        return NEU_OK;
    }

    if (fwrite(entry->data, 1, entry->size, stdout) != entry->size) {
        return NEU_ERR_IO;
    }
    if (entry->data[entry->size - 1] != '\n') {
        putchar('\n');
    }

    return NEU_OK;
}

int fs_delete(const char *name)
{
    FileEntry **link;
    FileEntry *entry;
    FileEntry *other;
    size_t gap;
    size_t size;
    int status;

    if (!ready) {
        return NEU_ERR_INVALID;
    }
    if (!valid_name(name)) {
        return NEU_ERR_INVALID;
    }

    status = security_check("delete", name);
    if (status != NEU_OK) {
        return status;
    }

    /* 二级指针找节点：删第一个和删中间的文件是同一段代码 */
    link = &files;
    while (*link != NULL && strcmp((*link)->name, name) != 0) {
        link = &(*link)->next;
    }

    if (*link == NULL) {
        return NEU_ERR_NOT_FOUND;
    }

    entry = *link;
    *link = entry->next;

    gap = (entry->size > 0) ? offset_of(entry) : 0;
    size = entry->size;
    free(entry);                        /* 节点还了，内容还在 disk 里 */

    /*
     * 把空洞合上：排在后面的文件整体往前挪 size 字节。
     * 目标一定在源的前面，所以一次 memmove 就够，重叠也没关系。
     */
    if (size > 0) {
        for (other = files; other != NULL; other = other->next) {
            if (other->size > 0 && offset_of(other) > gap) {
                memmove(other->data - size, other->data, other->size);
                other->data -= size;
            }
        }
        used -= size;
    }

    printf("Deleted '%s'.\n", name);
    return NEU_OK;
}

int fs_copy(const char *source, const char *destination)
{
    const FileEntry *src;
    FileEntry *copy;
    int status;

    if (!ready) {
        return NEU_ERR_INVALID;
    }
    if (!valid_name(source) || !valid_name(destination)) {
        return NEU_ERR_INVALID;
    }

    status = security_check("copy", source);
    if (status != NEU_OK) {
        return status;
    }

    src = find_file(source);
    if (src == NULL) {
        return NEU_ERR_NOT_FOUND;
    }
    if (find_file(destination) != NULL) {
        return NEU_ERR_CONFLICT;
    }

    /*
     * 直接把源文件的字节交给 fs_add。它只会往 disk 末尾追加，
     * 不会挪动已有的文件，所以 src->data 在整次调用里都是有效的。
     */
    status = fs_add(destination, src->data, src->size, src->executable);
    if (status != NEU_OK) {
        return status;
    }

    /* 副本继承原件的保护信息（组里商量的规则） */
    copy = find_file(destination);
    if (copy != NULL) {
        int i;

        copy->is_protected = src->is_protected;
        copy->allowed_count = src->allowed_count;
        for (i = 0; i < src->allowed_count; ++i) {
            copy_name(copy->allowed[i], src->allowed[i]);
        }
    }

    printf("Copied '%s' to '%s'.\n", source, destination);
    return NEU_OK;
}

int fs_rename(const char *old_name, const char *new_name)
{
    FileEntry *entry;
    int status;

    if (!ready) {
        return NEU_ERR_INVALID;
    }
    if (!valid_name(old_name) || !valid_name(new_name)) {
        return NEU_ERR_INVALID;
    }

    status = security_check("rename", old_name);
    if (status != NEU_OK) {
        return status;
    }

    entry = find_file(old_name);
    if (entry == NULL) {
        return NEU_ERR_NOT_FOUND;
    }
    if (strcmp(old_name, new_name) == 0) {
        return NEU_OK;
    }
    if (find_file(new_name) != NULL) {
        return NEU_ERR_CONFLICT;
    }

    copy_name(entry->name, new_name);   /* 旧名字比新名字长也不会留尾巴 */

    printf("Renamed '%s' to '%s'.\n", old_name, new_name);
    return NEU_OK;
}

/* ------------------------------------------------------------------------- */
/* 借出内容、安全信息                                                        */
/* ------------------------------------------------------------------------- */

int fs_read(const char *name, const void **data, size_t *size)
{
    FileEntry *entry;

    if (!ready) {
        return NEU_ERR_INVALID;
    }
    if (!valid_name(name) || data == NULL || size == NULL) {
        return NEU_ERR_INVALID;
    }

    *data = NULL;
    *size = 0;

    entry = find_file(name);
    if (entry == NULL) {
        return NEU_ERR_NOT_FOUND;
    }

    /*
     * 这里不查权限：fs_view 查的是 "view"，run 查的是 "run"，
     * 查哪一个由调用者决定，不然做不到"只能 run 不能 view"。
     */
    *data = entry->data;
    *size = entry->size;
    return NEU_OK;
}

int fs_protect(const char *name, const char *user)
{
    FileEntry *entry;
    int i;

    if (!ready) {
        return NEU_ERR_INVALID;
    }
    if (!valid_name(name) || !valid_name(user)) {
        return NEU_ERR_INVALID;
    }

    entry = find_file(name);
    if (entry == NULL) {
        return NEU_ERR_NOT_FOUND;
    }

    /* 已经在名单里就什么都不用做，重复 protect 不算错 */
    for (i = 0; i < entry->allowed_count; ++i) {
        if (strcmp(entry->allowed[i], user) == 0) {
            return NEU_OK;
        }
    }

    if (entry->allowed_count >= NEU_MAX_ACL) {
        return NEU_ERR_FULL;
    }

    copy_name(entry->allowed[entry->allowed_count], user);
    entry->allowed_count++;
    entry->is_protected = 1;
    return NEU_OK;
}

int fs_unprotect(const char *name)
{
    FileEntry *entry;

    if (!ready) {
        return NEU_ERR_INVALID;
    }
    if (!valid_name(name)) {
        return NEU_ERR_INVALID;
    }

    entry = find_file(name);
    if (entry == NULL) {
        return NEU_ERR_NOT_FOUND;
    }

    entry->is_protected = 0;
    entry->allowed_count = 0;
    memset(entry->allowed, 0, sizeof entry->allowed);
    return NEU_OK;
}
