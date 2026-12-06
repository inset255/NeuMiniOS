#include "neu_image.h"
#include "neu_common.h"

#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Little-endian encoding helpers                                     */
/* ------------------------------------------------------------------ */

static uint16_t read_le16(const unsigned char *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t read_le32(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void write_le16(unsigned char *p, uint16_t value)
{
    p[0] = (unsigned char)(value & 0xFFu);
    p[1] = (unsigned char)((value >> 8) & 0xFFu);
}

static void write_le32(unsigned char *p, uint32_t value)
{
    p[0] = (unsigned char)(value & 0xFFu);
    p[1] = (unsigned char)((value >> 8) & 0xFFu);
    p[2] = (unsigned char)((value >> 16) & 0xFFu);
    p[3] = (unsigned char)((value >> 24) & 0xFFu);
}

uint32_t neu_image_checksum(const void *data, size_t size)
{
    const unsigned char *bytes = (const unsigned char *)data;
    uint32_t hash = 2166136261u;
    size_t i;

    if (bytes == NULL || size == 0) {
        return 0;
    }

    for (i = 0; i < size; ++i) {
        hash ^= (uint32_t)bytes[i];
        hash *= 16777619u;
    }

    return hash;
}

/* ------------------------------------------------------------------ */
/* Validation                                                          */
/* ------------------------------------------------------------------ */

static int reject(const char **reason, const char *message)
{
    if (reason != NULL) {
        *reason = message;
    }
    return NEU_ERR_INVALID;
}

int neu_image_validate(const void *data, size_t size, NeuImageInfo *info,
                       const char **reason)
{
    const unsigned char *bytes = (const unsigned char *)data;
    uint16_t version;
    uint16_t header_size;
    uint32_t entry_point;
    uint32_t payload_size;
    uint32_t checksum;
    uint32_t flags;

    if (reason != NULL) {
        *reason = NULL;
    }

    if (bytes == NULL) {
        return reject(reason, "no image data");
    }
    if (size == 0) {
        return reject(reason, "image is empty");
    }
    if (size < (size_t)NEU_IMAGE_HEADER_SIZE) {
        return reject(reason, "image is shorter than the 24-byte header");
    }

    if (bytes[0] != (unsigned char)NEU_IMAGE_MAGIC0 ||
        bytes[1] != (unsigned char)NEU_IMAGE_MAGIC1 ||
        bytes[2] != (unsigned char)NEU_IMAGE_MAGIC2 ||
        bytes[3] != (unsigned char)NEU_IMAGE_MAGIC3) {
        return reject(reason, "bad magic (not a NeuMiniOS image)");
    }

    version = read_le16(bytes + 4);
    header_size = read_le16(bytes + 6);
    entry_point = read_le32(bytes + 8);
    payload_size = read_le32(bytes + 12);
    checksum = read_le32(bytes + 16);
    flags = read_le32(bytes + 20);

    if (version != (uint16_t)NEU_IMAGE_VERSION) {
        return reject(reason, "unsupported format version");
    }
    if (header_size != (uint16_t)NEU_IMAGE_HEADER_SIZE) {
        return reject(reason, "unexpected header size");
    }
    if (flags != 0u) {
        return reject(reason, "unsupported image flags");
    }
    if (entry_point == 0u) {
        return reject(reason, "entry point is zero");
    }
    if (payload_size > NEU_IMAGE_MAX_PAYLOAD) {
        return reject(reason, "payload is larger than the 4 MiB limit");
    }
    if (size - (size_t)NEU_IMAGE_HEADER_SIZE != (size_t)payload_size) {
        return reject(reason,
                      "payload size does not match the image length "
                      "(truncated or trailing data)");
    }
    if (payload_size == 0u) {
        return reject(reason, "payload is empty");
    }
    if (neu_image_checksum(bytes + NEU_IMAGE_HEADER_SIZE,
                           (size_t)payload_size) != checksum) {
        return reject(reason, "payload checksum mismatch (corrupt image)");
    }

    if (info != NULL) {
        info->version = version;
        info->entry_point = entry_point;
        info->payload_size = payload_size;
        info->payload_checksum = checksum;
        info->flags = flags;
    }

    return NEU_OK;
}

/* ------------------------------------------------------------------ */
/* Demo image                                                          */
/* ------------------------------------------------------------------ */

/*
 * Payload of the built-in demo program. NeuMiniOS does not execute payloads;
 * the bytes only prove that the loader carried a complete, checksummed image
 * from the file system to the process manager.
 */
static const char demo_payload[] =
    "NEUMINI-DEMO-PROGRAM v1\n"
    "entry: 0x00001000\n"
    "this payload is not executed, it only proves the load chain\n";

int neu_image_build_demo(unsigned char **out_bytes, size_t *out_size)
{
    const size_t payload_size = sizeof demo_payload - 1;
    const size_t total = (size_t)NEU_IMAGE_HEADER_SIZE + payload_size;
    unsigned char *image;
    uint32_t entry = 0x00001000u;

    if (out_bytes == NULL || out_size == NULL) {
        return NEU_ERR_INVALID;
    }

    *out_bytes = NULL;
    *out_size = 0;

    image = (unsigned char *)malloc(total);
    if (image == NULL) {
        return NEU_ERR_NOMEM;
    }

    image[0] = (unsigned char)NEU_IMAGE_MAGIC0;
    image[1] = (unsigned char)NEU_IMAGE_MAGIC1;
    image[2] = (unsigned char)NEU_IMAGE_MAGIC2;
    image[3] = (unsigned char)NEU_IMAGE_MAGIC3;
    write_le16(image + 4, (uint16_t)NEU_IMAGE_VERSION);
    write_le16(image + 6, (uint16_t)NEU_IMAGE_HEADER_SIZE);
    write_le32(image + 8, entry);
    write_le32(image + 12, (uint32_t)payload_size);
    write_le32(image + 16, neu_image_checksum(demo_payload, payload_size));
    write_le32(image + 20, 0u);

    memcpy(image + NEU_IMAGE_HEADER_SIZE, demo_payload, payload_size);

    *out_bytes = image;
    *out_size = total;
    return NEU_OK;
}
