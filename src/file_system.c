/*
 * file_system.c -- NeuMiniOS 文件管理子系统
 *
 * 照 Coursework Guide S8 的五条要求做：
 *
 *   1. Use one large block of memory as the Disk Image.
 *      -> disk_image 一块 NEU_DISK_SIZE 的内存，所有文件都住在里面
 *   2. Keep a linked list of all the files.
 *      -> FileEntry 的 next 串起来，file_head 是表头
 *   3. Use dynamic memory (for example malloc) to store each file in binary form.
 *      -> 节点用 malloc，文件字节从 Disk Image 里按 offset 切一段
 *   4. Store security information for each file.
 *      -> is_protected / owner / allowed[]，但只有 fs_protect() 会写
 *   5. For run: copy the program out of the Disk Image into Linux.
 *      -> 这一步在 process.c 里做，这边只负责把字节借出去
 *
 * 分配策略是"往上长"的 bump 分配：disk_used 只增不减，删除只释放节点、
 * 字节留在原地形成空洞；空间不够时 fs_compact() 把所有活文件压回底部。
 * 不做压实的话，反复 copy/delete 会把 64KB 慢慢耗光。
 */

#include "file_system.h"
#include "neu_common.h"
#include "security.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* 这一整块就是 Disk Image，file_head 是文件链表的头 */
static unsigned char *disk_image = NULL;
static size_t disk_used = 0;
static FileEntry *file_head = NULL;
static int fs_ready = 0;

/* ------------------------------------------------------------------------- */
/* 内部工具                                                                  */
/* ------------------------------------------------------------------------- */

static int ensure_ready(void)
{
    return fs_ready ? NEU_OK : NEU_ERR_INVALID;
}

/* 文件名 1..NEU_MAX_NAME_LEN-1 字节；超长一律报错，绝不截断 */
static int name_is_valid(const char *name)
{
    size_t length;

    if (name == NULL) {
        return 0;
    }

    length = strlen(name);
    return length > 0 && length < (size_t)NEU_MAX_NAME_LEN;
}

static FileEntry *find_file(const char *name)
{
    FileEntry *entry;

    for (entry = file_head; entry != NULL; entry = entry->next) {
        if (strcmp(entry->name, name) == 0) {
            return entry;
        }
    }

    return NULL;
}

/*
 * 把所有活文件压回 Disk Image 底部。
 *
 * 为什么要临时缓冲：两个文件在移动过程中可能互相重叠，经过 tmp 中转就与
 * 移动顺序无关了。
 */
static void fs_compact(void)
{
    unsigned char *tmp;
    FileEntry *entry;
    size_t offset = 0;

    if (disk_image == NULL) {
        return;
    }

    tmp = malloc(NEU_DISK_SIZE);
    if (tmp == NULL) {
        return;                         /* 挤不出临时空间就放弃，主逻辑会报 FULL */
    }

    for (entry = file_head; entry != NULL; entry = entry->next) {
        if (entry->size > 0) {
            memcpy(tmp + offset, entry->data, entry->size);
            offset += entry->size;
        }
    }
    memcpy(disk_image, tmp, offset);
    free(tmp);

    offset = 0;
    for (entry = file_head; entry != NULL; entry = entry->next) {
        if (entry->size > 0) {
            entry->data = disk_image + offset;   /* 指针必须跟着挪 */
            offset += entry->size;
        }
    }

    disk_used = offset;
}

/* 在 Disk Image 里要一段 size 字节；0 表示成功，-1 表示塞不下 */
static int disk_alloc(size_t size, unsigned char **out)
{
    if (size > NEU_DISK_SIZE) {
        return -1;
    }

    if (disk_used + size > NEU_DISK_SIZE) {
        fs_compact();
        if (disk_used + size > NEU_DISK_SIZE) {
            return -1;
        }
    }

    *out = disk_image + disk_used;
    disk_used += size;
    return 0;
}

/* 全部是可见 ASCII 或常见空白，就当文本打印；否则按二进制 dump */
static int is_text_data(const unsigned char *data, size_t size)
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

static void print_hex_dump(const unsigned char *data, size_t size)
{
    size_t offset;

    for (offset = 0; offset < size; offset += 16) {
        size_t i;

        printf("%08zx  ", offset);
        for (i = 0; i < 16; ++i) {
            if (offset + i < size) {
                printf("%02x ", data[offset + i]);
            } else {
                printf("   ");
            }
        }

        printf(" |");
        for (i = 0; i < 16 && offset + i < size; ++i) {
            unsigned char c = data[offset + i];
            putchar(isprint((int)c) ? (int)c : '.');
        }
        puts("|");
    }
}

/* ------------------------------------------------------------------------- */
/* 生命周期                                                                  */
/* ------------------------------------------------------------------------- */

int fs_init(void)
{
    if (fs_ready) {
        fs_shutdown();                  /* 重复初始化不泄漏 */
    }

    disk_image = malloc(NEU_DISK_SIZE);
    if (disk_image == NULL) {
        return NEU_ERR_NOMEM;
    }

    disk_used = 0;
    file_head = NULL;
    fs_ready = 1;
    return NEU_OK;
}

void fs_shutdown(void)
{
    FileEntry *entry = file_head;

    while (entry != NULL) {
        FileEntry *next = entry->next;
        free(entry);
        entry = next;
    }

    file_head = NULL;
    free(disk_image);
    disk_image = NULL;
    disk_used = 0;
    fs_ready = 0;
}

/* ------------------------------------------------------------------------- */
/* 对外接口                                                                  */
/* ------------------------------------------------------------------------- */

int fs_add(const char *name, const void *data, size_t size, int executable)
{
    FileEntry *entry;
    FileEntry *tail;
    unsigned char *where = NULL;

    if (!fs_ready) {
        return NEU_ERR_INVALID;
    }
    if (!name_is_valid(name)) {
        return NEU_ERR_INVALID;
    }
    if (size > 0 && data == NULL) {
        return NEU_ERR_INVALID;
    }
    if (find_file(name) != NULL) {
        return NEU_ERR_CONFLICT;
    }

    if (size > 0 && disk_alloc(size, &where) != 0) {
        return NEU_ERR_FULL;
    }

    entry = malloc(sizeof *entry);
    if (entry == NULL) {
        /* 只回退 disk_used：这段字节留在原地，下次压实会收掉 */
        disk_used -= size;
        return NEU_ERR_NOMEM;
    }

    memset(entry, 0, sizeof *entry);
    strncpy(entry->name, name, NEU_MAX_NAME_LEN - 1);
    entry->data = where;
    entry->size = size;
    entry->executable = executable;
    strncpy(entry->owner, security_current_user(), NEU_MAX_NAME_LEN - 1);

    if (size > 0) {
        memcpy(where, data, size);
    }

    /* 追加到尾部，链表顺序 == 装载顺序，list 看起来更自然 */
    if (file_head == NULL) {
        file_head = entry;
    } else {
        for (tail = file_head; tail->next != NULL; tail = tail->next) {
            /* 走到尾 */
        }
        tail->next = entry;
    }

    return NEU_OK;
}

const FileEntry *fs_lookup(const char *name)
{
    if (!fs_ready || !name_is_valid(name)) {
        return NULL;
    }
    return find_file(name);
}

int fs_count(void)
{
    int count = 0;
    FileEntry *entry;

    for (entry = file_head; entry != NULL; entry = entry->next) {
        ++count;
    }
    return count;
}

size_t fs_used(void)
{
    return disk_used;
}

int fs_protect(const char *name, const char *user)
{
    FileEntry *entry;
    int i;

    if (!fs_ready) {
        return NEU_ERR_INVALID;
    }
    if (!name_is_valid(name) || !name_is_valid(user)) {
        return NEU_ERR_INVALID;
    }

    entry = find_file(name);
    if (entry == NULL) {
        return NEU_ERR_NOT_FOUND;
    }

    for (i = 0; i < entry->allowed_count; ++i) {
        if (strcmp(entry->allowed[i], user) == 0) {
            return NEU_OK;              /* 已经在名单里，重复 protect 不报错 */
        }
    }

    if (entry->allowed_count >= NEU_MAX_ACL) {
        return NEU_ERR_FULL;
    }

    strncpy(entry->allowed[entry->allowed_count], user, NEU_MAX_NAME_LEN - 1);
    entry->allowed[entry->allowed_count][NEU_MAX_NAME_LEN - 1] = '\0';
    entry->allowed_count++;
    entry->is_protected = 1;
    return NEU_OK;
}

int fs_unprotect(const char *name)
{
    FileEntry *entry;

    if (!fs_ready) {
        return NEU_ERR_INVALID;
    }
    if (!name_is_valid(name)) {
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

int fs_list(void)
{
    FileEntry *entry;
    int status;

    status = ensure_ready();
    if (status != NEU_OK) {
        return status;
    }
    status = security_check("list", NULL);
    if (status != NEU_OK) {
        return status;
    }

    if (file_head == NULL) {
        puts("(no files)");
        return NEU_OK;
    }

    printf("%-24s %8s  %s\n", "NAME", "SIZE", "TYPE");
    for (entry = file_head; entry != NULL; entry = entry->next) {
        printf("%-24s %8zu  %s%s\n", entry->name, entry->size,
               entry->executable ? "program" : "data",
               entry->is_protected ? "  (protected)" : "");
    }
    return NEU_OK;
}

int fs_view(const char *name)
{
    const FileEntry *entry;
    int status;

    status = ensure_ready();
    if (status != NEU_OK) {
        return status;
    }
    if (!name_is_valid(name)) {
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

    if (is_text_data(entry->data, entry->size)) {
        if (fwrite(entry->data, 1, entry->size, stdout) != entry->size) {
            return NEU_ERR_IO;
        }
        if (entry->data[entry->size - 1] != '\n') {
            putchar('\n');
        }
    } else {
        printf("(binary file, %zu bytes)\n", entry->size);
        print_hex_dump(entry->data, entry->size);
    }

    return NEU_OK;
}

int fs_delete(const char *name)
{
    FileEntry **link;
    FileEntry *entry;
    int status;

    status = ensure_ready();
    if (status != NEU_OK) {
        return status;
    }
    if (!name_is_valid(name)) {
        return NEU_ERR_INVALID;
    }

    status = security_check("delete", name);
    if (status != NEU_OK) {
        return status;
    }

    /* 用二级指针找位置，删头结点和删中间结点是同一段代码 */
    link = &file_head;
    while (*link != NULL && strcmp((*link)->name, name) != 0) {
        link = &(*link)->next;
    }

    if (*link == NULL) {
        return NEU_ERR_NOT_FOUND;
    }

    entry = *link;
    *link = entry->next;
    free(entry);                        /* 只释放节点，字节留成空洞等压实 */

    printf("Deleted '%s'.\n", name);
    return NEU_OK;
}

int fs_copy(const char *source, const char *destination)
{
    FileEntry *entry;
    unsigned char *temp;
    int status;

    status = ensure_ready();
    if (status != NEU_OK) {
        return status;
    }
    if (!name_is_valid(source) || !name_is_valid(destination)) {
        return NEU_ERR_INVALID;
    }

    status = security_check("copy", source);
    if (status != NEU_OK) {
        return status;
    }

    entry = find_file(source);
    if (entry == NULL) {
        return NEU_ERR_NOT_FOUND;
    }
    if (find_file(destination) != NULL) {
        return NEU_ERR_CONFLICT;
    }

    /*
     * fs_add() 内部可能触发压实，压实会把 entry->data 挪走。
     * 先把源字节复制到临时缓冲，再交给 fs_add，就不会读到野指针。
     */
    temp = NULL;
    if (entry->size > 0) {
        temp = malloc(entry->size);
        if (temp == NULL) {
            return NEU_ERR_NOMEM;
        }
        memcpy(temp, entry->data, entry->size);
    }

    status = fs_add(destination, temp, entry->size, entry->executable);
    free(temp);

    if (status != NEU_OK) {
        return status;
    }

    /* 副本继承原件的保护设置（作业没说，全组商量后定的规则） */
    {
        FileEntry *copy = find_file(destination);

        if (copy != NULL) {
            int i;

            copy->is_protected = entry->is_protected;
            copy->allowed_count = entry->allowed_count;
            for (i = 0; i < entry->allowed_count; ++i) {
                strncpy(copy->allowed[i], entry->allowed[i], NEU_MAX_NAME_LEN - 1);
            }
        }
    }

    printf("Copied '%s' to '%s'.\n", source, destination);
    return NEU_OK;
}

int fs_rename(const char *old_name, const char *new_name)
{
    FileEntry *entry;
    int status;

    status = ensure_ready();
    if (status != NEU_OK) {
        return status;
    }
    if (!name_is_valid(old_name) || !name_is_valid(new_name)) {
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

    memset(entry->name, 0, sizeof entry->name);
    strncpy(entry->name, new_name, NEU_MAX_NAME_LEN - 1);

    printf("Renamed '%s' to '%s'.\n", old_name, new_name);
    return NEU_OK;
}

int fs_read(const char *name, const void **data, size_t *size)
{
    FileEntry *entry;

    if (!fs_ready) {
        return NEU_ERR_INVALID;
    }
    if (!name_is_valid(name) || data == NULL || size == NULL) {
        return NEU_ERR_INVALID;
    }

    *data = NULL;
    *size = 0;

    entry = find_file(name);
    if (entry == NULL) {
        return NEU_ERR_NOT_FOUND;
    }

    /*
     * 借出指针，不在这里做权限判断：
     * fs_view() 查的是 "view"，neuboot_run() 查的是 "run"，
     * 如果这里固定查一种，就做不到"只能 run 不能 view"的规则。
     */
    *data = entry->data;
    *size = entry->size;
    return NEU_OK;
}
