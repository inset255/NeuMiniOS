/*
 * main.c -- CLI 主循环与命令分发（全组共用）
 *
 * 照 Coursework Guide S6 做：
 *   - Show a $ prompt, like the Linux Bash shell.
 *   - Run any NeuMiniOS command typed at the prompt.
 *   - Show the output on a new line, then show a new prompt.
 *
 * 照 S11 把十条命令全部接上：
 *   list view delete copy rename  |  run plist stop  |  login protect
 * 另加 help / exit / unprotect（unprotect 是 S17 的加分项）。
 *
 * 错误约定：模块只返回状态码，文本统一在这里拼成
 *   Error: <命令> failed: <原因>.
 * 这样四个人的模块不会各写一套报错，演示时看起来是一个系统。
 */

#include "file_system.h"
#include "neuboot.h"
#include "neu_common.h"
#include "process.h"
#include "security.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* copy a b 是 3 个词，protect f u 也是 3 个，留一点余量 */
#define MAX_TOKENS 6

static void print_help(void)
{
    puts("NeuMiniOS commands:");
    puts("  list                         List all the files");
    puts("  view <file>                  Show what is inside a file");
    puts("  delete <file>                Delete a file from the Disk Image");
    puts("  copy <file> <new file>       Make a copy of a file");
    puts("  rename <file> <new name>     Give a file a new name");
    puts("  run <file>                   Run one of your programs");
    puts("  plist                        List all running processes");
    puts("  stop <id>                    Stop a running process");
    puts("  login <user> <password>      Log in as a user");
    puts("  protect <file> <user>        Let only that user use a file");
    puts("  unprotect <file>             Remove the protection (root only)");
    puts("  help                         Show this help");
    puts("  exit                         Leave NeuMiniOS");
}

/* 把一行切成词。返回词数，超过上限返回 -1。 */
static int split_args(char *line, char *tokens[], int max_tokens)
{
    int count = 0;
    char *token = strtok(line, " \t");

    while (token != NULL) {
        if (count == max_tokens) {
            return -1;
        }
        tokens[count++] = token;
        token = strtok(NULL, " \t");
    }

    return count;
}

/* 参数个数不对就打印用法，返回 0 让调用者跳过这条命令 */
static int require_args(int argc, int expected, const char *usage)
{
    if (argc != expected) {
        printf("Usage: %s\n", usage);
        return 0;
    }
    return 1;
}

/* stop 的参数必须是正整数；"stop abc" 在这里就被挡住，不会传进进程模块 */
static int parse_pid(const char *text, int *pid)
{
    char *end = NULL;
    long value;

    if (text == NULL || pid == NULL) {
        return 0;
    }

    errno = 0;
    value = strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' ||
        value <= 0 || value > 2147483647L) {
        return 0;
    }

    *pid = (int)value;
    return 1;
}

static void report_status(const char *action, int status)
{
    if (status == NEU_OK) {
        return;
    }

    if (status == NEU_ERR_NOT_IMPLEMENTED) {
        printf("Error: %s is not implemented yet.\n", action);
    } else {
        printf("Error: %s failed: %s.\n", action, neu_status_string(status));
    }
}

/*
 * 按依赖顺序启动，任一步失败就按相反顺序把已经起来的收掉，
 * 不留半启动状态。
 * 注意：Disk Image 的创建与文件装载在 neuboot_init() 里，
 * 因为那正是 Coursework Guide S10 的第 1-4 步。
 */
static int initialise_subsystems(const char *folder)
{
    if (security_init() != NEU_OK) {
        return 0;
    }
    if (process_init() != NEU_OK) {
        security_shutdown();
        return 0;
    }
    if (neuboot_init(folder) != NEU_OK) {
        process_shutdown();
        security_shutdown();
        return 0;
    }

    return 1;
}

static void shutdown_subsystems(void)
{
    neuboot_shutdown();                 /* 里面会关掉文件系统 */
    process_shutdown();
    security_shutdown();
}

int main(int argc, char *argv[])
{
    char input[128];
    char *tokens[MAX_TOKENS];
    const char *folder = (argc > 1) ? argv[1] : "disk";

    printf("NeuMiniOS %s\n", NEU_VERSION);
    puts("Type 'help' for commands.");

    if (!initialise_subsystems(folder)) {
        fputs("Error: failed to initialise NeuMiniOS.\n", stderr);
        return EXIT_FAILURE;
    }

    for (;;) {
        int count;

        /* S6：提示符是 $，而且要立刻显示，所以先 flush */
        printf("$ ");
        fflush(stdout);

        if (fgets(input, sizeof input, stdin) == NULL) {
            putchar('\n');
            break;
        }

        /*
         * 128 字节装不下一行时，剩下的部分会被当成下一条命令执行，
         * 所以整行丢弃并提示。
         */
        if (strchr(input, '\n') == NULL && !feof(stdin)) {
            int ch;

            while ((ch = getchar()) != '\n' && ch != EOF) {
                /* 丢掉 */
            }
            puts("Error: input line is too long.");
            continue;
        }

        input[strcspn(input, "\r\n")] = '\0';
        count = split_args(input, tokens, MAX_TOKENS);

        if (count < 0) {
            puts("Error: too many arguments.");
            continue;
        }
        if (count == 0) {
            continue;                   /* 空行：只再显示一次提示符 */
        }

        if (strcmp(tokens[0], "help") == 0) {
            if (require_args(count, 1, "help")) {
                print_help();
            }
        } else if (strcmp(tokens[0], "exit") == 0 ||
                   strcmp(tokens[0], "quit") == 0) {
            if (require_args(count, 1, "exit")) {
                break;
            }
        } else if (strcmp(tokens[0], "list") == 0) {
            if (require_args(count, 1, "list")) {
                report_status("list", fs_list());
            }
        } else if (strcmp(tokens[0], "view") == 0) {
            if (require_args(count, 2, "view <file>")) {
                report_status("view", fs_view(tokens[1]));
            }
        } else if (strcmp(tokens[0], "delete") == 0) {
            if (require_args(count, 2, "delete <file>")) {
                report_status("delete", fs_delete(tokens[1]));
            }
        } else if (strcmp(tokens[0], "copy") == 0) {
            if (require_args(count, 3, "copy <file> <new file>")) {
                report_status("copy", fs_copy(tokens[1], tokens[2]));
            }
        } else if (strcmp(tokens[0], "rename") == 0) {
            if (require_args(count, 3, "rename <file> <new name>")) {
                report_status("rename", fs_rename(tokens[1], tokens[2]));
            }
        } else if (strcmp(tokens[0], "run") == 0) {
            if (require_args(count, 2, "run <file>")) {
                report_status("run", neuboot_run(tokens[1]));
            }
        } else if (strcmp(tokens[0], "plist") == 0) {
            if (require_args(count, 1, "plist")) {
                report_status("plist", process_list());
            }
        } else if (strcmp(tokens[0], "stop") == 0) {
            int pid;

            if (!require_args(count, 2, "stop <id>")) {
                continue;
            }
            if (!parse_pid(tokens[1], &pid)) {
                puts("Error: PID must be a positive integer.");
                continue;
            }
            report_status("stop", process_stop(pid));
        } else if (strcmp(tokens[0], "login") == 0) {
            if (require_args(count, 3, "login <user> <password>")) {
                int status = security_login(tokens[1], tokens[2]);

                if (status == NEU_OK) {
                    printf("Logged in as %s\n", security_current_user());
                } else {
                    report_status("login", status);
                }
            }
        } else if (strcmp(tokens[0], "protect") == 0) {
            if (require_args(count, 3, "protect <file> <user>")) {
                int status = security_protect(tokens[1], tokens[2]);

                if (status == NEU_OK) {
                    printf("'%s' may now view and run '%s'.\n",
                           tokens[2], tokens[1]);
                } else {
                    report_status("protect", status);
                }
            }
        } else if (strcmp(tokens[0], "unprotect") == 0) {
            if (require_args(count, 2, "unprotect <file>")) {
                int status = security_unprotect(tokens[1]);

                if (status == NEU_OK) {
                    printf("'%s' is no longer protected.\n", tokens[1]);
                } else {
                    report_status("unprotect", status);
                }
            }
        } else {
            printf("Error: No such command '%s'.\n", tokens[0]);
        }
    }

    shutdown_subsystems();
    return EXIT_SUCCESS;
}
