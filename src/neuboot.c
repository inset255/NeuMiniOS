#include "neuboot.h"
#include "file_system.h"
#include "neu_common.h"
#include "neu_image.h"
#include "process.h"
#include "security.h"

#include <stdio.h>
#include <string.h>

/*
 * NeuBoot owns the load chain only: authorise, fetch the image bytes, validate
 * the header, hand the image to the process manager. It never walks the file
 * table itself and never schedules anything.
 *
 * The image is a borrowed pointer into the file system. process_create() copies
 * it, so the boot loader does not need to duplicate the buffer and the process
 * stays valid even if the file is deleted later.
 */
int neuboot_init(void)
{
    printf("[BOOT] NeuMiniOS boot loader ready (image format v%u, "
           "%u-byte header).\n",
           (unsigned int)NEU_IMAGE_VERSION,
           (unsigned int)NEU_IMAGE_HEADER_SIZE);
    return NEU_OK;
}

void neuboot_shutdown(void)
{
    puts("[BOOT] Shutdown.");
}

int neuboot_run(const char *filename)
{
    const void *image = NULL;
    size_t image_size = 0;
    NeuImageInfo info;
    const char *reason = NULL;
    int pid = 0;
    int status;

    if (filename == NULL || filename[0] == '\0' ||
        strlen(filename) >= (size_t)NEU_MAX_NAME_LEN) {
        return NEU_ERR_INVALID;
    }

    status = security_check("run", filename);
    if (status != NEU_OK) {
        return status;
    }

    status = fs_read(filename, &image, &image_size);
    if (status != NEU_OK) {
        if (status == NEU_ERR_NOT_FOUND) {
            printf("[BOOT] Image '%s' was not found.\n", filename);
        }
        return status;
    }

    if (image == NULL || image_size == 0) {
        printf("[BOOT] Rejected '%s': image is empty.\n", filename);
        return NEU_ERR_INVALID;
    }

    memset(&info, 0, sizeof info);
    status = neu_image_validate(image, image_size, &info, &reason);
    if (status != NEU_OK) {
        printf("[BOOT] Rejected '%s': %s.\n", filename,
               reason != NULL ? reason : "invalid image");
        return status;
    }

    printf("[BOOT] Image '%s' accepted: %lu bytes, entry 0x%08lx, "
           "%lu byte payload, checksum 0x%08lx.\n",
           filename, (unsigned long)image_size,
           (unsigned long)info.entry_point,
           (unsigned long)info.payload_size,
           (unsigned long)info.payload_checksum);

    status = process_create(filename, image, image_size, &pid);
    if (status != NEU_OK) {
        return status;
    }

    printf("[BOOT] Loaded '%s' as PID %d.\n", filename, pid);
    return NEU_OK;
}
