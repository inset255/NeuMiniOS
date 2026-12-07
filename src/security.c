/*
 * security.c -- NeuMiniOS 安全子系统
 *
 * 照 Coursework Guide S9 做：
 * 模块负责人：Daiqihao Dai 
 *   login <user> <password>
 *     - Keep a list of users and their passwords.       -> users[]
 *     - Remember who is logged in.                      -> current_user
 *     - A successful login logs out the user before.    -> 直接覆盖 current_user
 *
 *   protect <file> <user>
 *     - Only the root user can use protect.             -> 检查 current_user
 *     - It lets that user view or run the file.         -> 白名单 + security_check
 *     - Use it again to give more users access.         -> fs_protect 追加
 *     - No other user, apart from root, can use it.     -> 默认拒绝
 *     - Every file starts unprotected.                  -> FileEntry 初始为 0
 *
 * 数据放在两个地方：
 *   用户表、当前用户   —— 在这个文件里
 *   每个文件的保护信息 —— 在 FileEntry 里（fs.c 定义），本文件只通过
 *                        fs_lookup() 读、通过 fs_protect()/fs_unprotect() 写
 */

#include "security.h"
#include "file_system.h"
#include "neu_common.h"

#include <stdio.h>
#include <string.h>

typedef struct {
    char name[NEU_MAX_NAME_LEN];
    char password[NEU_MAX_NAME_LEN];
} User;

static User users[NEU_MAX_USERS];
static int user_count = 0;
static char current_user[NEU_MAX_NAME_LEN] = "guest";
static int security_ready = 0;

int security_init(void)
{
    static const char *const defaults[][2] = {
        { "guest", "guest" },
        { "root",  "root"  },
        { "alice", "1234"  }
    };
    size_t i;

    memset(users, 0, sizeof users);
    user_count = 0;

    for (i = 0; i < sizeof defaults / sizeof defaults[0]; ++i) {
        strncpy(users[user_count].name, defaults[i][0], NEU_MAX_NAME_LEN - 1);
        strncpy(users[user_count].password, defaults[i][1], NEU_MAX_NAME_LEN - 1);
        ++user_count;
    }

    security_ready = 1;

    /*
     * 这里给一个安全的默认值，让"没有引导器"的单元测试也能直接用。
     * 但开机时真正执行 S10 第 4 步的是 neuboot_init() 对
     * security_set_boot_user() 的显式调用——不依赖这个默认值。
     */
    return security_set_boot_user();
}

/*
 * 开机把会话设成 guest（S10 第 4 步）。
 * 无参数：只能设成 guest，不能用来免密提权。
 */
int security_set_boot_user(void)
{
    if (!security_ready) {
        return NEU_ERR_INVALID;
    }

    memset(current_user, 0, sizeof current_user);
    strncpy(current_user, "guest", NEU_MAX_NAME_LEN - 1);
    return NEU_OK;
}

void security_shutdown(void)
{
    memset(users, 0, sizeof users);
    user_count = 0;
    memset(current_user, 0, sizeof current_user);
    strncpy(current_user, "guest", NEU_MAX_NAME_LEN - 1);
    security_ready = 0;
}

const char *security_current_user(void)
{
    return current_user;
}

int security_login(const char *user, const char *password)
{
    int i;

    if (!security_ready || user == NULL || password == NULL ||
        user[0] == '\0' || password[0] == '\0') {
        return NEU_ERR_INVALID;
    }

    for (i = 0; i < user_count; ++i) {
        if (strcmp(users[i].name, user) != 0) {
            continue;
        }
        if (strcmp(users[i].password, password) != 0) {
            return NEU_ERR_AUTH;
        }

        /* 登录成功就顶掉前一个人：这正是"上一次登录被登出"的实现 */
        memset(current_user, 0, sizeof current_user);
        strncpy(current_user, users[i].name, NEU_MAX_NAME_LEN - 1);
        return NEU_OK;
    }

    return NEU_ERR_AUTH;
}

int security_protect(const char *file, const char *user)
{
    if (!security_ready) {
        return NEU_ERR_INVALID;
    }
    if (strcmp(current_user, "root") != 0) {
        return NEU_ERR_PERMISSION;
    }
    return fs_protect(file, user);
}

int security_unprotect(const char *file)
{
    if (!security_ready) {
        return NEU_ERR_INVALID;
    }
    if (strcmp(current_user, "root") != 0) {
        return NEU_ERR_PERMISSION;
    }
    return fs_unprotect(file);
}

/*
 * 全系统唯一的权限判断入口。
 *
 * root 永远放行；文件没被保护就放行；被保护时只有白名单里的人能用。
 * "run" 额外要求文件是程序——数据文件不能 run。
 */
int security_check(const char *operation, const char *resource)
{
    const FileEntry *entry;
    int want_run;
    int i;

    if (!security_ready || operation == NULL || operation[0] == '\0') {
        return NEU_ERR_INVALID;
    }

    /* 这三条命令不针对具体文件，放行 */
    if (strcmp(operation, "list") == 0 ||
        strcmp(operation, "plist") == 0 ||
        strcmp(operation, "stop") == 0) {
        return NEU_OK;
    }

    if (resource == NULL || resource[0] == '\0') {
        return NEU_ERR_INVALID;
    }

    want_run = (strcmp(operation, "run") == 0);

    entry = fs_lookup(resource);
    if (entry == NULL) {
        return NEU_ERR_NOT_FOUND;
    }

    if (want_run && !entry->executable) {
        return NEU_ERR_INVALID;
    }

    if (strcmp(current_user, "root") == 0) {
        return NEU_OK;
    }
    if (!entry->is_protected) {
        return NEU_OK;
    }

    for (i = 0; i < entry->allowed_count; ++i) {
        if (strcmp(entry->allowed[i], current_user) == 0) {
            return NEU_OK;
        }
    }

    return NEU_ERR_PERMISSION;
}
