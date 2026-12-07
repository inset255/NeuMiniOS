#ifndef NEU_COMMON_H
#define NEU_COMMON_H

#include <stddef.h>

/*
 * NeuMiniOS 0.3.0
 *
 * 这一版把骨架补成"可以承接四个子系统实现"的形态：
 * 十条课业命令全部有入口，文件系统是 Disk Image + 链表，run 真的 fork + exec。
 *
 * 相对 0.2.0-skeleton 的改动清单见 docs/改进说明.md。
 */
#define NEU_VERSION "0.3.0"

/* 文件名 / 用户名缓冲区长度（含结尾的 '\0'，所以名字最长 49 字符） */
#define NEU_MAX_NAME_LEN 50

/* Disk Image：一整块内存，装全部文件（Coursework Guide S8） */
#define NEU_DISK_SIZE (64 * 1024)

/* 进程表上限：Coursework Guide S7 要求 "Manage up to 5 running processes" */
#define NEU_MAX_PROCESSES 5

/* 用户表上限、单个受保护文件允许的用户数上限 */
#define NEU_MAX_USERS 8
#define NEU_MAX_ACL 8

typedef enum NeuStatus {
    NEU_OK = 0,
    NEU_ERR_INVALID = -1,
    NEU_ERR_NOT_FOUND = -2,
    NEU_ERR_FULL = -3,
    NEU_ERR_NOMEM = -4,
    NEU_ERR_NOT_IMPLEMENTED = -5,
    NEU_ERR_PERMISSION = -6,
    NEU_ERR_CONFLICT = -7,
    NEU_ERR_IO = -8,
    NEU_ERR_AUTH = -9
} NeuStatus;

const char *neu_status_string(int status);

#endif
