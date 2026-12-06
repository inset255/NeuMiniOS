#ifndef NEU_COMMON_H
#define NEU_COMMON_H

#include <stddef.h>

#define NEU_VERSION "0.2.0"
#define NEU_MAX_FILES 10
#define NEU_MAX_PROCESSES 16
#define NEU_MAX_NAME_LEN 50

typedef enum NeuStatus {
    NEU_OK = 0,
    NEU_ERR_INVALID = -1,
    NEU_ERR_NOT_FOUND = -2,
    NEU_ERR_FULL = -3,
    NEU_ERR_NOMEM = -4,
    NEU_ERR_NOT_IMPLEMENTED = -5,
    NEU_ERR_PERMISSION = -6,
    NEU_ERR_CONFLICT = -7,
    NEU_ERR_IO = -8
} NeuStatus;

const char *neu_status_string(int status);

#endif
