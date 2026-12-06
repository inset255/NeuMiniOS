#include "file_system.h"
#include "neu_common.h"
#include "neu_image.h"
#include "security.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * In-memory "disk": a fixed table of file slots. Each file owns one heap
 * buffer with its exact byte count (no NUL terminator is stored, so binary
 * images survive unchanged). Slots are reused round-robin by free_slot().
 */
typedef struct FileEntry {
    int in_use;
    char name[NEU_MAX_NAME_LEN];
    unsigned char *data;
    size_t size;
} FileEntry;

static FileEntry files[NEU_MAX_FILES];
static int fs_ready = 0;

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

static int ensure_ready(void)
{
    return fs_ready ? NEU_OK : NEU_ERR_INVALID;
}

/*
 * A usable file name is non-empty and fits in the entry, so it always has a
 * terminating NUL. Rejecting long names instead of truncating them keeps
 * "copy a b" and "copy a <48 chars + junk>" from silently colliding.
 */
static int valid_name(const char *name)
{
    size_t length;

    if (name == NULL) {
        return 0;
    }

    length = strlen(name);
    return length > 0 && length < (size_t)NEU_MAX_NAME_LEN;
}

static FileEntry *find_file(const char *name)
{
    size_t i;

    for (i = 0; i < NEU_MAX_FILES; ++i) {
        if (files[i].in_use && strcmp(files[i].name, name) == 0) {
            return &files[i];
        }
    }

    return NULL;
}

static FileEntry *free_slot(void)
{
    size_t i;

    for (i = 0; i < NEU_MAX_FILES; ++i) {
        if (!files[i].in_use) {
            return &files[i];
        }
    }

    return NULL;
}

static size_t used_slots(void)
{
    size_t i;
    size_t used = 0;

    for (i = 0; i < NEU_MAX_FILES; ++i) {
        if (files[i].in_use) {
            ++used;
        }
    }

    return used;
}

/*
 * Insert a new file. The data is copied into a freshly allocated buffer that
 * the file system owns from then on; the caller keeps ownership of its own
 * copy. An empty file keeps a NULL buffer and size 0.
 */
static int store_file(const char *name, const void *data, size_t size)
{
    FileEntry *slot;
    unsigned char *copy = NULL;

    if (!valid_name(name) || (data == NULL && size > 0)) {
        return NEU_ERR_INVALID;
    }

    if (find_file(name) != NULL) {
        return NEU_ERR_CONFLICT;
    }

    slot = free_slot();
    if (slot == NULL) {
        return NEU_ERR_FULL;
    }

    if (size > 0) {
        copy = (unsigned char *)malloc(size);
        if (copy == NULL) {
            return NEU_ERR_NOMEM;
        }
        memcpy(copy, data, size);
    }

    memset(slot, 0, sizeof *slot);
    memcpy(slot->name, name, strlen(name) + 1);
    slot->data = copy;
    slot->size = size;
    slot->in_use = 1;

    return NEU_OK;
}

/* A file is shown as text when every byte is printable ASCII or whitespace. */
static int is_text(const unsigned char *data, size_t size)
{
    size_t i;

    for (i = 0; i < size; ++i) {
        unsigned char byte = data[i];

        if (byte == '\t' || byte == '\n' || byte == '\r') {
            continue;
        }
        if (byte < 0x20 || byte > 0x7E) {
            return 0;
        }
    }

    return 1;
}

static void print_hex_dump(const unsigned char *data, size_t size)
{
    size_t offset;

    for (offset = 0; offset < size; offset += 16) {
        size_t i;

        printf("  %08lx  ", (unsigned long)offset);

        for (i = 0; i < 16; ++i) {
            if (offset + i < size) {
                printf("%02x ", (unsigned int)data[offset + i]);
            } else {
                fputs("   ", stdout);
            }
            if (i == 7) {
                putchar(' ');
            }
        }

        putchar('|');
        for (i = 0; i < 16 && offset + i < size; ++i) {
            unsigned char byte = data[offset + i];
            putchar((byte >= 0x20 && byte <= 0x7E) ? (int)byte : '.');
        }
        puts("|");
    }
}

/* ------------------------------------------------------------------ */
/* Demo content                                                        */
/* ------------------------------------------------------------------ */

static const char seed_notes[] =
    "NeuMiniOS notes\n"
    "---------------\n"
    "Every command travels through the same chain:\n"
    "  CLI -> security -> subsystem -> status code -> CLI\n"
    "\n"
    "Useful commands:\n"
    "  list              show this file table\n"
    "  view notes.txt    show a file\n"
    "  copy a.txt b.txt  duplicate a file\n"
    "  run demo.bin      load a program image\n"
    "  plist             show the process table\n";

static const char seed_todo[] =
    "TODO (group of four)\n"
    "1. File Management: owner of src/file_system.c\n"
    "2. Security: owner of src/security.c\n"
    "3. NeuBoot: owner of src/neuboot.c\n"
    "4. Process Management: owner of src/process.c\n"
    "\n"
    "Agree on the image format with the teacher before the demo.\n";

static const unsigned char seed_bad_image[] =
    "this file is plain text, not a NeuMiniOS image\n";

static const unsigned char seed_system_image[] =
    "NeuMiniOS system image\n"
    "This file is protected: only an admin session may delete or rename it.\n";

/*
 * Fill the table with a small but realistic starting state so that both the
 * success path (run demo.bin) and the documented failure paths (empty file,
 * bad magic, truncated image, protected file) can be demonstrated.
 */
static int seed_demo_files(void)
{
    unsigned char *image = NULL;
    size_t image_size = 0;
    int status;

    status = store_file("notes.txt", seed_notes, sizeof seed_notes - 1);
    if (status == NEU_OK) {
        status = store_file("todo.txt", seed_todo, sizeof seed_todo - 1);
    }
    if (status == NEU_OK) {
        status = store_file("sys.bin", seed_system_image,
                            sizeof seed_system_image - 1);
    }
    if (status == NEU_OK) {
        status = store_file("empty.bin", NULL, 0);
    }
    if (status == NEU_OK) {
        status = store_file("bad.bin", seed_bad_image,
                            sizeof seed_bad_image - 1);
    }

    if (status == NEU_OK) {
        status = neu_image_build_demo(&image, &image_size);
    }
    if (status == NEU_OK) {
        status = store_file("demo.bin", image, image_size);
    }
    if (status == NEU_OK) {
        /* Keep the header but cut the payload short: a truncated image. */
        status = store_file("trunc.bin", image,
                            image_size > 40 ? 40 : image_size);
    }

    free(image);
    return status;
}

/* ------------------------------------------------------------------ */
/* Public interface                                                    */
/* ------------------------------------------------------------------ */

int fs_init(void)
{
    int status;

    memset(files, 0, sizeof files);
    fs_ready = 1;

    status = seed_demo_files();
    if (status != NEU_OK) {
        fs_shutdown();
        return status;
    }

    return NEU_OK;
}

void fs_shutdown(void)
{
    size_t i;

    for (i = 0; i < NEU_MAX_FILES; ++i) {
        free(files[i].data);
        files[i].data = NULL;
        files[i].size = 0;
        files[i].name[0] = '\0';
        files[i].in_use = 0;
    }
    fs_ready = 0;
}

int fs_list(void)
{
    size_t i;
    size_t used;
    int status;

    status = ensure_ready();
    if (status != NEU_OK) {
        return status;
    }

    status = security_check("list", NULL);
    if (status != NEU_OK) {
        return status;
    }

    used = used_slots();
    printf("Files: %lu/%d in use\n", (unsigned long)used, NEU_MAX_FILES);

    if (used == 0) {
        puts("  (no files)");
        return NEU_OK;
    }

    printf("  %-24s %8s\n", "NAME", "SIZE");
    for (i = 0; i < NEU_MAX_FILES; ++i) {
        if (!files[i].in_use) {
            continue;
        }
        printf("  %-24s %8lu\n", files[i].name, (unsigned long)files[i].size);
    }

    return NEU_OK;
}

int fs_view(const char *name)
{
    FileEntry *entry;
    int status;

    status = ensure_ready();
    if (status != NEU_OK) {
        return status;
    }
    if (!valid_name(name)) {
        return NEU_ERR_INVALID;
    }

    status = security_check("view", name);
    if (status != NEU_OK) {
        return status;
    }

    entry = find_file(name);
    if (entry == NULL) {
        return NEU_ERR_NOT_FOUND;
    }

    if (entry->size == 0) {
        printf("--- %s (0 bytes) ---\n", entry->name);
        puts("(empty file)");
        return NEU_OK;
    }

    if (is_text(entry->data, entry->size)) {
        printf("--- %s (%lu bytes) ---\n", entry->name,
               (unsigned long)entry->size);
        fwrite(entry->data, 1, entry->size, stdout);
        if (entry->data[entry->size - 1] != '\n') {
            putchar('\n');
        }
    } else {
        printf("--- %s (%lu bytes, binary) ---\n", entry->name,
               (unsigned long)entry->size);
        print_hex_dump(entry->data, entry->size);
    }

    return NEU_OK;
}

int fs_delete(const char *name)
{
    FileEntry *entry;
    int status;

    status = ensure_ready();
    if (status != NEU_OK) {
        return status;
    }
    if (!valid_name(name)) {
        return NEU_ERR_INVALID;
    }

    status = security_check("delete", name);
    if (status != NEU_OK) {
        return status;
    }

    entry = find_file(name);
    if (entry == NULL) {
        return NEU_ERR_NOT_FOUND;
    }

    free(entry->data);
    entry->data = NULL;
    entry->size = 0;
    entry->name[0] = '\0';
    entry->in_use = 0;

    printf("Deleted '%s'.\n", name);
    return NEU_OK;
}

int fs_copy(const char *source, const char *destination)
{
    FileEntry *entry;
    int status;

    status = ensure_ready();
    if (status != NEU_OK) {
        return status;
    }
    if (!valid_name(source) || !valid_name(destination)) {
        return NEU_ERR_INVALID;
    }

    /* Reading the source needs read access, creating the copy needs write. */
    status = security_check("view", source);
    if (status != NEU_OK) {
        return status;
    }
    status = security_check("copy", destination);
    if (status != NEU_OK) {
        return status;
    }

    entry = find_file(source);
    if (entry == NULL) {
        return NEU_ERR_NOT_FOUND;
    }
    if (strcmp(source, destination) == 0) {
        return NEU_ERR_CONFLICT;
    }
    if (find_file(destination) != NULL) {
        return NEU_ERR_CONFLICT;
    }

    status = store_file(destination, entry->data, entry->size);
    if (status != NEU_OK) {
        return status;
    }

    printf("Copied '%s' to '%s'.\n", source, destination);
    return NEU_OK;
}

int fs_rename(const char *old_name, const char *new_name)
{
    FileEntry *entry;
    int status;

    status = ensure_ready();
    if (status != NEU_OK) {
        return status;
    }
    if (!valid_name(old_name) || !valid_name(new_name)) {
        return NEU_ERR_INVALID;
    }

    status = security_check("rename", old_name);
    if (status != NEU_OK) {
        return status;
    }
    status = security_check("rename", new_name);
    if (status != NEU_OK) {
        return status;
    }

    entry = find_file(old_name);
    if (entry == NULL) {
        return NEU_ERR_NOT_FOUND;
    }
    if (strcmp(old_name, new_name) == 0) {
        puts("Renamed a file to itself; nothing to do.");
        return NEU_OK;
    }
    if (find_file(new_name) != NULL) {
        return NEU_ERR_CONFLICT;
    }

    memcpy(entry->name, new_name, strlen(new_name) + 1);
    printf("Renamed '%s' to '%s'.\n", old_name, new_name);
    return NEU_OK;
}

int fs_read(const char *name, const void **data, size_t *size)
{
    FileEntry *entry;
    int status;

    status = ensure_ready();
    if (status != NEU_OK) {
        return status;
    }
    if (!valid_name(name) || data == NULL || size == NULL) {
        return NEU_ERR_INVALID;
    }

    *data = NULL;
    *size = 0;

    entry = find_file(name);
    if (entry == NULL) {
        return NEU_ERR_NOT_FOUND;
    }

    *data = entry->data;
    *size = entry->size;
    return NEU_OK;
}
