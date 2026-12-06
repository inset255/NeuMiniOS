#ifndef NEU_FILE_SYSTEM_H
#define NEU_FILE_SYSTEM_H

#include <stddef.h>

int fs_init(void);
void fs_shutdown(void);

int fs_list(void);
int fs_view(const char *name);
int fs_delete(const char *name);
int fs_copy(const char *source, const char *destination);
int fs_rename(const char *old_name, const char *new_name);

/*
 * Return a borrowed pointer to the file contents. The caller must not free it.
 * The pointer is valid until the file system is modified or shut down.
 */
int fs_read(const char *name, const void **data, size_t *size);

#endif
