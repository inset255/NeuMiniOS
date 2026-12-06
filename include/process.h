#ifndef NEU_PROCESS_H
#define NEU_PROCESS_H

#include <stddef.h>

typedef enum ProcessState {
    PROCESS_READY = 0,
    PROCESS_RUNNING,
    PROCESS_STOPPED,
    PROCESS_TERMINATED
} ProcessState;

typedef struct NeuProcess NeuProcess;

int process_init(void);
void process_shutdown(void);

int process_list(void);
int process_stop(int pid);

/*
 * Create a process from an already-loaded image.
 * The process subsystem must copy the image if it keeps it after this call.
 */
int process_create(const char *name, const void *image, size_t image_size,
                   int *out_pid);

#endif
