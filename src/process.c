#include "process.h"
#include "neu_common.h"
#include "security.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Process Control Block. The image is owned by the process: process_create()
 * copies the caller's borrowed buffer so the process survives any change the
 * file system makes afterwards (delete, rename, shutdown).
 */
struct NeuProcess {
    int pid;
    char name[NEU_MAX_NAME_LEN];
    ProcessState state;
    unsigned char *image;
    size_t image_size;
    struct NeuProcess *next;
};

static NeuProcess *process_head = NULL;
static int next_pid = 1;
static int process_count = 0;
static int process_ready = 0;

static const char *state_name(ProcessState state)
{
    switch (state) {
    case PROCESS_READY:
        return "ready";
    case PROCESS_RUNNING:
        return "running";
    case PROCESS_STOPPED:
        return "stopped";
    case PROCESS_TERMINATED:
        return "terminated";
    default:
        return "unknown";
    }
}

static NeuProcess *find_process(int pid)
{
    NeuProcess *current = process_head;

    while (current != NULL) {
        if (current->pid == pid) {
            return current;
        }
        current = current->next;
    }

    return NULL;
}

/* Append so plist shows processes in creation order. */
static void append_process(NeuProcess *process)
{
    if (process_head == NULL) {
        process_head = process;
        return;
    }

    {
        NeuProcess *tail = process_head;

        while (tail->next != NULL) {
            tail = tail->next;
        }
        tail->next = process;
    }
}

int process_init(void)
{
    process_head = NULL;
    next_pid = 1;
    process_count = 0;
    process_ready = 1;
    return NEU_OK;
}

void process_shutdown(void)
{
    NeuProcess *current = process_head;

    while (current != NULL) {
        NeuProcess *next = current->next;
        free(current->image);
        free(current);
        current = next;
    }

    process_head = NULL;
    next_pid = 1;
    process_count = 0;
    process_ready = 0;
}

int process_list(void)
{
    NeuProcess *current;
    int status;

    if (!process_ready) {
        return NEU_ERR_INVALID;
    }

    status = security_check("plist", NULL);
    if (status != NEU_OK) {
        return status;
    }

    printf("Processes: %d/%d\n", process_count, NEU_MAX_PROCESSES);

    if (process_head == NULL) {
        puts("  (no processes)");
        return NEU_OK;
    }

    printf("  %3s  %-9s %7s  %s\n", "PID", "STATE", "SIZE", "NAME");
    for (current = process_head; current != NULL; current = current->next) {
        printf("  %3d  %-9s %7lu  %s\n", current->pid,
               state_name(current->state), (unsigned long)current->image_size,
               current->name);
    }

    return NEU_OK;
}

int process_stop(int pid)
{
    NeuProcess *process;
    int status;

    if (!process_ready || pid <= 0) {
        return NEU_ERR_INVALID;
    }

    status = security_check("stop", NULL);
    if (status != NEU_OK) {
        return status;
    }

    process = find_process(pid);
    if (process == NULL) {
        return NEU_ERR_NOT_FOUND;
    }
    if (process->state == PROCESS_STOPPED) {
        printf("PID %d ('%s') is already stopped.\n", process->pid,
               process->name);
        return NEU_OK;
    }
    if (process->state == PROCESS_TERMINATED) {
        return NEU_ERR_INVALID;
    }

    process->state = PROCESS_STOPPED;
    printf("PID %d ('%s') stopped.\n", process->pid, process->name);
    return NEU_OK;
}

int process_create(const char *name, const void *image, size_t image_size,
                   int *out_pid)
{
    NeuProcess *process;
    unsigned char *image_copy;
    size_t name_length;

    if (!process_ready || name == NULL || image == NULL || image_size == 0 ||
        out_pid == NULL) {
        return NEU_ERR_INVALID;
    }

    name_length = strlen(name);
    if (name_length == 0 || name_length >= (size_t)NEU_MAX_NAME_LEN) {
        return NEU_ERR_INVALID;
    }

    if (process_count >= NEU_MAX_PROCESSES) {
        return NEU_ERR_FULL;
    }

    process = (NeuProcess *)calloc(1, sizeof *process);
    if (process == NULL) {
        return NEU_ERR_NOMEM;
    }

    image_copy = (unsigned char *)malloc(image_size);
    if (image_copy == NULL) {
        free(process);
        return NEU_ERR_NOMEM;
    }
    memcpy(image_copy, image, image_size);

    memcpy(process->name, name, name_length + 1);
    process->image = image_copy;
    process->image_size = image_size;
    process->state = PROCESS_READY;
    process->pid = next_pid++;
    process->next = NULL;

    append_process(process);
    ++process_count;

    *out_pid = process->pid;
    return NEU_OK;
}
