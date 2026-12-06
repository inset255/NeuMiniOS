#include "file_system.h"
#include "neuboot.h"
#include "neu_common.h"
#include "process.h"
#include "security.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_TOKENS 4

static void print_help(void)
{
    puts("NeuMiniOS commands:");
    puts("  list                         List files");
    puts("  view <file>                  Show file contents");
    puts("  delete <file>                Delete a file");
    puts("  copy <file> <new file>       Copy a file");
    puts("  rename <file> <new name>     Rename a file");
    puts("  run <file>                   Load and start a program image");
    puts("  plist                        List processes");
    puts("  stop <pid>                   Stop a process");
    puts("  help                         Show this help");
    puts("  exit                         Leave NeuMiniOS");
}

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

static int require_args(int argc, int expected, const char *usage)
{
    if (argc != expected) {
        printf("Usage: %s\n", usage);
        return 0;
    }
    return 1;
}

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
 * Bring the subsystems up in dependency order and unwind everything that did
 * come up if a later one fails, so a failed start never leaks or leaves half
 * of the system running.
 */
static int initialise_subsystems(void)
{
    if (fs_init() != NEU_OK) {
        return 0;
    }
    if (security_init() != NEU_OK) {
        fs_shutdown();
        return 0;
    }
    if (process_init() != NEU_OK) {
        security_shutdown();
        fs_shutdown();
        return 0;
    }
    if (neuboot_init() != NEU_OK) {
        process_shutdown();
        security_shutdown();
        fs_shutdown();
        return 0;
    }

    return 1;
}

static void shutdown_subsystems(void)
{
    neuboot_shutdown();
    process_shutdown();
    security_shutdown();
    fs_shutdown();
}

int main(void)
{
    char input[128];
    char *tokens[MAX_TOKENS];

    printf("NeuMiniOS %s\n", NEU_VERSION);
    puts("Type 'help' for commands.");

    if (!initialise_subsystems()) {
        fputs("Error: failed to initialise NeuMiniOS.\n", stderr);
        return EXIT_FAILURE;
    }

    for (;;) {
        int argc;

        printf("neu> ");
        fflush(stdout);

        if (fgets(input, sizeof input, stdin) == NULL) {
            putchar('\n');
            break;
        }

        /*
         * The buffer is 128 bytes. When the line did not finish inside it the
         * remainder would otherwise be executed as a second command, so drain
         * it and report the line as too long.
         */
        if (strchr(input, '\n') == NULL && !feof(stdin)) {
            int ch;

            while ((ch = getchar()) != '\n' && ch != EOF) {
                /* discard */
            }
            puts("Error: input line is too long.");
            continue;
        }

        input[strcspn(input, "\r\n")] = '\0';
        argc = split_args(input, tokens, MAX_TOKENS);

        if (argc < 0) {
            puts("Error: too many arguments.");
            continue;
        }
        if (argc == 0) {
            continue;
        }

        if (strcmp(tokens[0], "help") == 0) {
            if (require_args(argc, 1, "help")) {
                print_help();
            }
        } else if (strcmp(tokens[0], "exit") == 0 ||
                   strcmp(tokens[0], "quit") == 0) {
            if (require_args(argc, 1, "exit")) {
                break;
            }
        } else if (strcmp(tokens[0], "list") == 0) {
            if (require_args(argc, 1, "list")) {
                report_status("list", fs_list());
            }
        } else if (strcmp(tokens[0], "view") == 0) {
            if (require_args(argc, 2, "view <file>")) {
                report_status("view", fs_view(tokens[1]));
            }
        } else if (strcmp(tokens[0], "delete") == 0) {
            if (require_args(argc, 2, "delete <file>")) {
                report_status("delete", fs_delete(tokens[1]));
            }
        } else if (strcmp(tokens[0], "copy") == 0) {
            if (require_args(argc, 3, "copy <file> <new file>")) {
                report_status("copy", fs_copy(tokens[1], tokens[2]));
            }
        } else if (strcmp(tokens[0], "rename") == 0) {
            if (require_args(argc, 3, "rename <file> <new name>")) {
                report_status("rename", fs_rename(tokens[1], tokens[2]));
            }
        } else if (strcmp(tokens[0], "run") == 0) {
            if (require_args(argc, 2, "run <file>")) {
                report_status("run", neuboot_run(tokens[1]));
            }
        } else if (strcmp(tokens[0], "plist") == 0) {
            if (require_args(argc, 1, "plist")) {
                report_status("plist", process_list());
            }
        } else if (strcmp(tokens[0], "stop") == 0) {
            int pid;

            if (!require_args(argc, 2, "stop <pid>")) {
                continue;
            }
            if (!parse_pid(tokens[1], &pid)) {
                puts("Error: PID must be a positive integer.");
                continue;
            }
            report_status("stop", process_stop(pid));
        } else {
            printf("Error: No such command '%s'.\n", tokens[0]);
        }
    }

    shutdown_subsystems();
    return EXIT_SUCCESS;
}
