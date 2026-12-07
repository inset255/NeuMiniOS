#include "neu_common.h"

const char *neu_status_string(int status)
{
    switch (status) {
    case NEU_OK:
        return "ok";
    case NEU_ERR_INVALID:
        return "invalid argument";
    case NEU_ERR_NOT_FOUND:
        return "not found";
    case NEU_ERR_FULL:
        return "capacity full";
    case NEU_ERR_NOMEM:
        return "out of memory";
    case NEU_ERR_NOT_IMPLEMENTED:
        return "not implemented";
    case NEU_ERR_PERMISSION:
        return "permission denied";
    case NEU_ERR_CONFLICT:
        return "name conflict";
    case NEU_ERR_IO:
        return "I/O error";
    case NEU_ERR_AUTH:
        return "authentication failed";
    default:
        return "unknown error";
    }
}
