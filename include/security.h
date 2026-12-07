#ifndef NEU_SECURITY_H
#define NEU_SECURITY_H

/*
 * NeuMiniOS 安全子系统（Coursework Guide S9）
 *
 *   login <user> <password>   用户表、记住谁登录了、登录会顶掉前一个人
 *   protect <file> <user>     只有 root 能用；可重复调用加更多人；
 *                             除 root 外其他人不能用受保护文件；
 *                             每个文件一开始都不受保护
 *
 * 权限判断只有一个入口：security_check()。
 * 由各操作模块在自己入口处调用，不要只在 CLI 里判断。
 */

int security_init(void);
void security_shutdown(void);

/*
 * operation 取 "list" / "view" / "delete" / "copy" / "rename" /
 * "run" / "plist" / "stop"，resource 是文件名（list/plist/stop 传 NULL）。
 * 放行返回 NEU_OK，否则返回具体错误码。
 */
int security_check(const char *operation, const char *resource);

/* 当前登录的用户名，永不为 NULL。NeuBoot 之后是 "guest"。 */
const char *security_current_user(void);

/*
 * 引导阶段专用：把当前会话设成 guest（Coursework Guide S10 第 4 步）。
 *
 * 由 NeuBoot 在开机时调用一次，让"设置用户为 guest"成为引导器主动执行的动作，
 * 而不是依赖 security_init() 的默认值（默认值哪天改了，第 4 步就会静默失效）。
 *
 * 刻意**不接收参数**：它只能是 guest，不能被当成"把任意用户设为当前用户"的旁路
 * （否则任何调用方都能免密变成 root）。正常切换用户请走 security_login()。
 */
int security_set_boot_user(void);

/* 成功返回 NEU_OK；用户名或密码错返回 NEU_ERR_AUTH。 */
int security_login(const char *user, const char *password);

/* 只有 root 能调用。转发给 fs_protect() / fs_unprotect()。 */
int security_protect(const char *file, const char *user);
int security_unprotect(const char *file);

#endif
