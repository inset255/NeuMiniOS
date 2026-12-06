#ifndef NEU_IMAGE_H
#define NEU_IMAGE_H

#include <stddef.h>
#include <stdint.h>

/*
 * NeuMiniOS program image format.
 *
 * The course handout does not define a binary image format, so this module
 * owns a single, documented, provisional format. When the teacher publishes
 * the official format, only this file and neu_image.c must change: NeuBoot,
 * the file system and the process manager only see "bytes + size".
 *
 * All multi-byte fields are little-endian.
 *
 *   offset  size  field
 *   ------  ----  -------------------------------------------------------
 *        0     4  magic          'N' 'E' 'U' 'B'
 *        4     2  version        NEU_IMAGE_VERSION (1)
 *        6     2  header size    NEU_IMAGE_HEADER_SIZE (24)
 *        8     4  entry point    first address the loader would jump to
 *       12     4  payload size   bytes that follow the header
 *       16     4  payload crc    FNV-1a 32 bit checksum of the payload
 *       20     4  flags          reserved, must be 0
 *
 * The bytes after the header are the payload (the simulated program code).
 */

#define NEU_IMAGE_MAGIC0 'N'
#define NEU_IMAGE_MAGIC1 'E'
#define NEU_IMAGE_MAGIC2 'U'
#define NEU_IMAGE_MAGIC3 'B'

#define NEU_IMAGE_VERSION 1u
#define NEU_IMAGE_HEADER_SIZE 24u
#define NEU_IMAGE_MAX_PAYLOAD ((uint32_t)(4u * 1024u * 1024u))

/* What the boot loader learned from a validated header. */
typedef struct NeuImageInfo {
    uint32_t version;
    uint32_t entry_point;
    uint32_t payload_size;
    uint32_t payload_checksum;
    uint32_t flags;
} NeuImageInfo;

/*
 * FNV-1a 32 bit checksum. Returns 0 when data is NULL and size is not 0.
 */
uint32_t neu_image_checksum(const void *data, size_t size);

/*
 * Validate an image.
 *
 * Returns NEU_OK when the image is a well formed NeuMiniOS image. Otherwise a
 * NeuStatus error code is returned and, when info is not NULL, reason receives
 * a short static string describing the problem ("..." does not end with a
 * full stop; the caller adds punctuation). reason may be NULL.
 *
 * info (optional) only receives values on success.
 */
int neu_image_validate(const void *data, size_t size, NeuImageInfo *info,
                       const char **reason);

/*
 * Build a small valid demo image on the heap.
 *
 * On success *out_bytes is a malloc()ed buffer the caller must free(), and
 * *out_size is its total size including the header. Returns NEU_ERR_NOMEM when
 * the allocation fails and NEU_ERR_INVALID on bad arguments.
 */
int neu_image_build_demo(unsigned char **out_bytes, size_t *out_size);

#endif /* NEU_IMAGE_H */
