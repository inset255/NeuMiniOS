/*
 * security.c -- NeuMiniOS 安全子系统
 *
 * 照 Coursework Guide S9 做：
 * 模块负责人：Daiqihao Dai
 *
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
 * 这个文件整体只干两件事：
 *   1. 记人：一张用户表 + 一个"当前登录是谁"的变量
 *   2. 判权：一个 security_check()，全系统所有要判断权限的地方都只调它
 *
 * 数据放在两个地方：
 *   用户表、当前用户   —— 在这个文件里
 *   每个文件的保护信息 —— 在 FileEntry 里（file_system.h 定义），本文件
 *                        只通过 fs_lookup() 读、通过 fs_protect()/fs_unprotect() 写
 */

#include "security.h"
#include "file_system.h"
#include "neu_common.h"

#include <stdio.h>
#include <string.h>

/*
 * 一条用户记录：用户名 + 密码。
 *
 * 用定长数组而不是 char *，是为了和项目其他地方保持一致：
 * 结构体整体拷贝时字符串跟着走，不需要额外 malloc / free，
 * 也就不会出现"复制完忘记释放"或者"释放两次"的问题。
 */
typedef struct {
    char name[NEU_MAX_NAME_LEN];       /* 用户名，最长 49 字节 + '\0' */
    char password[NEU_MAX_NAME_LEN];   /* 明文密码。教学系统，作业未要求哈希 */
} User;

/*
 * 全部安全状态都在这四个 static 变量里。
 * 外部只能通过本文件的函数访问，别的模块改不到这些值。
 */
static User users[NEU_MAX_USERS];      /* 用户表，上限 8 个（见 neu_common.h） */
static int user_count = 0;             /* 表里实际装了几个用户 */
static char current_user[NEU_MAX_NAME_LEN] = "guest";  /* 当前登录名，永不为空串 */
static int security_ready = 0;         /* 0 = 尚未初始化，所有接口会拒绝服务 */

/*
 * 初始化：装默认账号 -> 置就绪标志 -> 把会话设成 guest。
 *
 * 四个默认账号写在 defaults 表里：guest/root 是作业 S9 要求的账号，
 * alice/bob 是 Test Handout S4 要的两个普通用户。想加人就在表里加一行。
 */
int security_init(void)
{
    static const char *const defaults[][2] = {
        { "guest", "guest" },
        { "root",  "root"  },
        { "alice", "1234"  },
        { "bob",   "1234"  }
    };
    size_t i;

    memset(users, 0, sizeof users);    /* 先整体清零，避免残留上一次的数据 */
    user_count = 0;

    for (i = 0; i < sizeof defaults / sizeof defaults[0]; ++i) {
        /* 只拷 LEN-1 字节，保证结尾一定留得下 '\0'，不会越界 */
        strncpy(users[user_count].name, defaults[i][0], NEU_MAX_NAME_LEN - 1);
        strncpy(users[user_count].password, defaults[i][1], NEU_MAX_NAME_LEN - 1);
        ++user_count;
    }

    security_ready = 1;                /* 先置就绪，下面那个函数会检查它 */

    /*
     * 这里给一个安全的默认值，让"没有引导器"的单元测试也能直接用。
     * 但开机时真正执行 S10 第 4 步的是 neuboot_init() 对
     * security_set_boot_user() 的显式调用——不依赖这个默认值。
     */
    return security_set_boot_user();
}

/*
 * 开机把会话设成 guest（S10 第 4 步）。
 *
 * 刻意不接收参数：它只能是 guest，不能被当成"把任意用户设为当前用户"的旁路，
 * 否则任何调用方都能一句话免密变成 root。正常切换用户请走 security_login()。
 */
int security_set_boot_user(void)
{
    if (!security_ready) {             /* 没初始化就调用，属于调用顺序错误 */
        return NEU_ERR_INVALID;
    }

    /* 先清零再拷贝：既清掉旧用户名，也保证结尾是 '\0' */
    memset(current_user, 0, sizeof current_user);
    strncpy(current_user, "guest", NEU_MAX_NAME_LEN - 1);
    return NEU_OK;
}

/*
 * 关机清理。
 *
 * 除了释放状态，还做了一件安全上的事：把用户表整体清零，
 * 让内存里不留明文密码。同时把 security_ready 复位成 0，
 * 防止关机后再被调用时用"看起来还能用"的旧数据。
 */
void security_shutdown(void)
{
    memset(users, 0, sizeof users);
    user_count = 0;
    memset(current_user, 0, sizeof current_user);
    strncpy(current_user, "guest", NEU_MAX_NAME_LEN - 1);
    security_ready = 0;
}

/*
 * 返回当前登录的用户名。
 *
 * 返回 const 指针：调用者能读不能改；它指向 static 数组，生命周期到进程结束，
 * 所以调用方不需要（也不能）free。
 */
const char *security_current_user(void)
{
    return current_user;
}

/*
 * 登录：成功返回 NEU_OK，用户名或密码错返回 NEU_ERR_AUTH。
 *
 * 设计要点：失败时绝不改动 current_user。
 * 如果失败就登出，任何人乱输几次密码就能把别人踢下线，等于拒绝服务。
 */
int security_login(const char *user, const char *password)
{
    int i;

    /* 未初始化 / 空指针 / 空串，都算非法参数，根本不用去比密码 */
    if (!security_ready || user == NULL || password == NULL ||
        user[0] == '\0' || password[0] == '\0') {
        return NEU_ERR_INVALID;
    }

    /*
     * 先按用户名找人，找到之后再比密码。
     * 顺序不能反：如果先比密码，用户名的存在性就会通过"错在哪个环节"泄露出去。
     */
    for (i = 0; i < user_count; ++i) {
        if (strcmp(users[i].name, user) != 0) {
            continue;
        }
        if (strcmp(users[i].password, password) != 0) {
            return NEU_ERR_AUTH;       /* 名字对、密码错：当前用户保持原样 */
        }

        /* 登录成功就顶掉前一个人：这正是"上一次登录被登出"的实现 */
        memset(current_user, 0, sizeof current_user);
        strncpy(current_user, users[i].name, NEU_MAX_NAME_LEN - 1);
        return NEU_OK;
    }

    return NEU_ERR_AUTH;               /* 走完一圈没找到这个人 */
}

/*
 * protect <file> <user>：把 user 加进 file 的白名单。
 *
 * 这里只做"守门"——判断调用者是不是 root；真正的写入交给 fs_protect()。
 * 所以安全字段只有一个写入口（file_system.h 里写明了这条约定）。
 *
 * 顺序上先判 root 再碰文件系统：非 root 不管文件在不在，拿到的都是同一条
 * permission denied，没法用错误码去试探某个文件是否存在。
 */
int security_protect(const char *file, const char *user)
{
    if (!security_ready) {
        return NEU_ERR_INVALID;
    }
    if (strcmp(current_user, "root") != 0) {
        return NEU_ERR_PERMISSION;
    }
    return fs_protect(file, user);      /* 去重、判满、追加都在 fs_protect 里 */
}

/*
 * unprotect <file>：撤销保护并清空白名单（加分项）。
 *
 * 同样只给 root。撤销比加保护更危险——一按就对所有人开放，
 * 所以这道门和 protect 一样严。
 */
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
 * 由各操作模块在自己入口处调用（file_system 的五个操作 + neuboot 的 run），
 * 而不是只在命令行里判断——这样绕过 CLI 也绕不过检查。
 *
 * 判断分五步，顺序不可调换，理由写在每一步上面。
 * 放行返回 NEU_OK，否则返回具体错误码。
 */
int security_check(const char *operation, const char *resource)
{
    const FileEntry *entry;
    int want_run;
    int i;

    /* ① 状态与参数检查：没初始化、或操作名是空，一律非法 */
    if (!security_ready || operation == NULL || operation[0] == '\0') {
        return NEU_ERR_INVALID;
    }

    /* ② 这三条命令不针对具体文件（resource 传的是 NULL），直接放行 */
    if (strcmp(operation, "list") == 0 ||
        strcmp(operation, "plist") == 0 ||
        strcmp(operation, "stop") == 0) {
        return NEU_OK;
    }

    /* 其余命令都必须给文件名，没给就是调用方用错了接口 */
    if (resource == NULL || resource[0] == '\0') {
        return NEU_ERR_INVALID;
    }

    /* 把"是不是 run"先算成布尔，后面只判这个变量，避免重复做字符串比较 */
    want_run = (strcmp(operation, "run") == 0);

    /* ③ 找文件：找不到就报 not found，而不是报权限错 */
    entry = fs_lookup(resource);
    if (entry == NULL) {
        return NEU_ERR_NOT_FOUND;
    }

    /*
     * ④ 类型检查：run 只对程序有意义。
     *
     * 这一步刻意放在权限判断之前：数据文件不能执行属于"类型错误"，
     * 跟你是谁无关，连 root 也该看到同一条 invalid argument。
     */
    if (want_run && !entry->executable) {
        return NEU_ERR_INVALID;
    }

    /*
     * ⑤ 权限判断，四条规则按顺序走：
     *    root 放行            —— 超级用户不受保护限制
     *    文件没被保护就放行   —— 默认状态下人人可用
     *    白名单命中就放行     —— 被 root 授权过的用户
     *    其余一律拒绝         —— 这就是"默认拒绝"
     */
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

    return NEU_ERR_PERMISSION;          /* 兜底：不匹配任何一条，就拒绝 */
}
