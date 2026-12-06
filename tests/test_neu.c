/*
 * NeuMiniOS module tests.
 *
 * Everything is driven through the public headers, exactly like the CLI does,
 * so the tests exercise the same contracts the other subsystems rely on.
 *
 * Build and run with:  make test
 *
 * Module functions print to stdout; that output is expected and is not part of
 * the assertions. Only return codes and the bytes exchanged between modules
 * are checked.
 */

/*
 * setenv() is POSIX, and strict -std=c11 hides it on glibc. Ask for the POSIX
 * declarations explicitly before any system header is included.
 */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include "file_system.h"
#include "neu_common.h"
#include "neu_image.h"
#include "neuboot.h"
#include "process.h"
#include "security.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks = 0;
static int failures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        ++checks;                                                            \
        if (!(cond)) {                                                       \
            ++failures;                                                      \
            printf("  FAIL line %d: %s\n", __LINE__, #cond);                 \
        }                                                                    \
    } while (0)

#define CHECK_STATUS(expr, expected)                                         \
    do {                                                                     \
        int actual_ = (expr);                                                \
        int wanted_ = (expected);                                            \
        ++checks;                                                            \
        if (actual_ != wanted_) {                                            \
            ++failures;                                                      \
            printf("  FAIL line %d: %s returned %d (%s), expected %d (%s)\n",\
                   __LINE__, #expr, actual_, neu_status_string(actual_),     \
                   wanted_, neu_status_string(wanted_));                     \
        }                                                                    \
    } while (0)

static void section(const char *title)
{
    printf("\n[TEST] %s\n", title);
    fflush(stdout);
}

static void use_user(const char *user)
{
#if defined(_WIN32)
    _putenv_s("NEUMINIOS_USER", user);
#else
    setenv("NEUMINIOS_USER", user, 1);
#endif
    security_shutdown();
    security_init();
}

static void fill_name(char *buffer, size_t length, char filler)
{
    memset(buffer, filler, length - 1);
    buffer[length - 1] = '\0';
}

/* ------------------------------------------------------------------ */
/* Image format                                                        */
/* ------------------------------------------------------------------ */

static void test_image_format(void)
{
    unsigned char *image = NULL;
    NeuImageInfo info;
    const char *reason = NULL;
    size_t size = 0;

    section("image format");

    CHECK_STATUS(neu_image_build_demo(&image, &size), NEU_OK);
    CHECK(image != NULL);
    CHECK(size > (size_t)NEU_IMAGE_HEADER_SIZE);

    if (image == NULL) {
        return;
    }

    memset(&info, 0, sizeof info);
    CHECK_STATUS(neu_image_validate(image, size, &info, &reason), NEU_OK);
    CHECK(info.version == NEU_IMAGE_VERSION);
    CHECK(info.entry_point == 0x00001000u);
    CHECK(info.payload_size == size - NEU_IMAGE_HEADER_SIZE);
    CHECK(info.payload_checksum ==
          neu_image_checksum(image + NEU_IMAGE_HEADER_SIZE,
                             size - NEU_IMAGE_HEADER_SIZE));

    CHECK_STATUS(neu_image_validate(NULL, 0, NULL, &reason),
                 NEU_ERR_INVALID);
    CHECK(reason != NULL);

    reason = NULL;
    CHECK_STATUS(neu_image_validate(image, 0, NULL, &reason),
                 NEU_ERR_INVALID);
    CHECK(reason != NULL && strcmp(reason, "image is empty") == 0);

    reason = NULL;
    CHECK_STATUS(neu_image_validate(image, NEU_IMAGE_HEADER_SIZE - 1, NULL,
                                    &reason),
                 NEU_ERR_INVALID);
    CHECK(reason != NULL);

    /* Each mutation below must be refused with a distinct reason. */
    {
        static const char *const expected[] = {
            "bad magic (not a NeuMiniOS image)",
            "unsupported format version",
            "unexpected header size",
            "unsupported image flags",
            "entry point is zero",
            "payload is larger than the 4 MiB limit",
            "payload size does not match the image length "
            "(truncated or trailing data)",
            "payload size does not match the image length "
            "(truncated or trailing data)",
            "payload checksum mismatch (corrupt image)",
        };
        unsigned char *bad = (unsigned char *)malloc(size + 1);
        size_t i;

        CHECK(bad != NULL);
        if (bad == NULL) {
            free(image);
            return;
        }

        for (i = 0; i < sizeof expected / sizeof expected[0]; ++i) {
            memcpy(bad, image, size);
            reason = NULL;

            switch (i) {
            case 0: /* magic */
                bad[0] = 'X';
                break;
            case 1: /* version */
                bad[4] = 2;
                break;
            case 2: /* header size */
                bad[6] = 16;
                break;
            case 3: /* flags */
                bad[20] = 1;
                break;
            case 4: /* entry point */
                bad[8] = bad[9] = bad[10] = bad[11] = 0;
                break;
            case 5: /* absurd payload size, outside the 4 MiB limit */
                bad[15] = 0x7F;
                break;
            case 6: /* truncated: one byte missing */
                CHECK_STATUS(neu_image_validate(bad, size - 1, NULL, &reason),
                             NEU_ERR_INVALID);
                CHECK(reason != NULL && strcmp(reason, expected[i]) == 0);
                continue;
            case 7: /* trailing garbage */
                bad[size] = 0xAA;
                CHECK_STATUS(neu_image_validate(bad, size + 1, NULL, &reason),
                             NEU_ERR_INVALID);
                CHECK(reason != NULL && strcmp(reason, expected[i]) == 0);
                continue;
            default: /* one corrupt payload byte */
                bad[NEU_IMAGE_HEADER_SIZE] ^= 0xFF;
                break;
            }

            CHECK_STATUS(neu_image_validate(bad, size, NULL, &reason),
                         NEU_ERR_INVALID);
            CHECK(reason != NULL && strcmp(reason, expected[i]) == 0);
        }

        /* A header that claims an empty payload, and nothing after it. */
        memcpy(bad, image, NEU_IMAGE_HEADER_SIZE);
        bad[12] = bad[13] = bad[14] = bad[15] = 0;
        reason = NULL;
        CHECK_STATUS(neu_image_validate(bad, NEU_IMAGE_HEADER_SIZE, NULL,
                                        &reason),
                     NEU_ERR_INVALID);
        CHECK(reason != NULL && strcmp(reason, "payload is empty") == 0);

        free(bad);
    }

    free(image);
}

/* ------------------------------------------------------------------ */
/* Security                                                            */
/* ------------------------------------------------------------------ */

static void test_security(void)
{
    section("security policy (student)");

    CHECK(strcmp(security_current_user(), "student") == 0);
    CHECK_STATUS(security_check("list", NULL), NEU_OK);
    CHECK_STATUS(security_check("view", "notes.txt"), NEU_OK);
    CHECK_STATUS(security_check("delete", "notes.txt"), NEU_OK);
    CHECK_STATUS(security_check("rename", "notes.txt"), NEU_OK);
    CHECK_STATUS(security_check("copy", "newfile.txt"), NEU_OK);
    CHECK_STATUS(security_check("run", "demo.bin"), NEU_OK);
    CHECK_STATUS(security_check("plist", NULL), NEU_OK);
    CHECK_STATUS(security_check("stop", NULL), NEU_OK);

    CHECK_STATUS(security_check("unknown-operation", NULL), NEU_ERR_INVALID);
    CHECK_STATUS(security_check(NULL, NULL), NEU_ERR_INVALID);
    CHECK_STATUS(security_check("", NULL), NEU_ERR_INVALID);

    section("security policy (protected resources)");
    CHECK_STATUS(security_check("delete", "sys.bin"), NEU_ERR_PERMISSION);
    CHECK_STATUS(security_check("rename", "sys.bin"), NEU_ERR_PERMISSION);
    CHECK_STATUS(security_check("copy", "sys.bin"), NEU_ERR_PERMISSION);
    CHECK_STATUS(security_check("view", "sys.bin"), NEU_OK);
    CHECK_STATUS(security_check("run", "sys.bin"), NEU_OK);
}

/* ------------------------------------------------------------------ */
/* File system                                                         */
/* ------------------------------------------------------------------ */

static void test_file_system(void)
{
    const void *data = NULL;
    const void *copy_data = NULL;
    size_t size = 0;
    size_t copy_size = 0;
    char long_name[NEU_MAX_NAME_LEN + 8];

    section("file system: reading");

    CHECK_STATUS(fs_list(), NEU_OK);
    CHECK_STATUS(fs_read("demo.bin", &data, &size), NEU_OK);
    CHECK(data != NULL && size > (size_t)NEU_IMAGE_HEADER_SIZE);
    CHECK_STATUS(fs_read("missing.bin", &data, &size), NEU_ERR_NOT_FOUND);
    CHECK(data == NULL && size == 0);
    CHECK_STATUS(fs_read(NULL, &data, &size), NEU_ERR_INVALID);
    CHECK_STATUS(fs_read("notes.txt", NULL, &size), NEU_ERR_INVALID);
    CHECK_STATUS(fs_read("notes.txt", &data, NULL), NEU_ERR_INVALID);
    CHECK_STATUS(fs_view("notes.txt"), NEU_OK);
    CHECK_STATUS(fs_view("missing.txt"), NEU_ERR_NOT_FOUND);
    CHECK_STATUS(fs_view("empty.bin"), NEU_OK);
    CHECK_STATUS(fs_view("demo.bin"), NEU_OK);

    fill_name(long_name, sizeof long_name, 'a');
    CHECK_STATUS(fs_read(long_name, &data, &size), NEU_ERR_INVALID);
    CHECK_STATUS(fs_view(long_name), NEU_ERR_INVALID);
    CHECK_STATUS(fs_delete(long_name), NEU_ERR_INVALID);
    CHECK_STATUS(fs_copy(long_name, "x.txt"), NEU_ERR_INVALID);
    CHECK_STATUS(fs_rename("notes.txt", long_name), NEU_ERR_INVALID);

    section("file system: copy / rename / delete");

    CHECK_STATUS(fs_copy("notes.txt", "copy1.txt"), NEU_OK);
    CHECK_STATUS(fs_read("notes.txt", &data, &size), NEU_OK);
    CHECK_STATUS(fs_read("copy1.txt", &copy_data, &copy_size), NEU_OK);
    CHECK(size == copy_size);
    CHECK(data != copy_data); /* a copy owns its own buffer */
    CHECK(size == 0 || memcmp(data, copy_data, size) == 0);

    CHECK_STATUS(fs_copy("notes.txt", "copy1.txt"), NEU_ERR_CONFLICT);
    CHECK_STATUS(fs_copy("notes.txt", "notes.txt"), NEU_ERR_CONFLICT);
    CHECK_STATUS(fs_copy("missing.txt", "copy2.txt"), NEU_ERR_NOT_FOUND);
    CHECK_STATUS(fs_copy("demo.bin", "demo-copy.bin"), NEU_OK);

    CHECK_STATUS(fs_rename("copy1.txt", "copy2.txt"), NEU_OK);
    CHECK_STATUS(fs_read("copy1.txt", &copy_data, &copy_size),
                 NEU_ERR_NOT_FOUND);
    CHECK_STATUS(fs_read("copy2.txt", &copy_data, &copy_size), NEU_OK);
    CHECK_STATUS(fs_rename("copy2.txt", "notes.txt"), NEU_ERR_CONFLICT);
    CHECK_STATUS(fs_rename("copy2.txt", "copy2.txt"), NEU_OK);
    CHECK_STATUS(fs_rename("missing.txt", "other.txt"), NEU_ERR_NOT_FOUND);

    CHECK_STATUS(fs_delete("copy2.txt"), NEU_OK);
    CHECK_STATUS(fs_delete("copy2.txt"), NEU_ERR_NOT_FOUND);
    CHECK_STATUS(fs_delete("missing.txt"), NEU_ERR_NOT_FOUND);
    CHECK_STATUS(fs_delete(NULL), NEU_ERR_INVALID);

    section("file system: protected files");

    CHECK_STATUS(fs_delete("sys.bin"), NEU_ERR_PERMISSION);
    CHECK_STATUS(fs_rename("notes.txt", "sys.bin"), NEU_ERR_PERMISSION);
    CHECK_STATUS(fs_copy("notes.txt", "sys.bin"), NEU_ERR_PERMISSION);
    CHECK_STATUS(fs_view("sys.bin"), NEU_OK);

    section("file system: full table");

    {
        char name[16];
        int created = 0;
        int status;
        int i;

        /* One slot is already taken by demo-copy.bin. */
        for (i = 0; i < NEU_MAX_FILES + 2; ++i) {
            sprintf(name, "fill%02d.txt", i);
            status = fs_copy("notes.txt", name);
            if (status == NEU_OK) {
                ++created;
            } else if (status == NEU_ERR_FULL) {
                CHECK(created > 0);
                break;
            } else {
                ++failures;
                printf("  FAIL unexpected copy status %d (%s)\n", status,
                       neu_status_string(status));
                break;
            }
        }
        CHECK_STATUS(fs_copy("notes.txt", "onemore.txt"), NEU_ERR_FULL);

        /* Freeing a slot must make the table usable again. */
        sprintf(name, "fill%02d.txt", 0);
        CHECK_STATUS(fs_delete(name), NEU_OK);
        CHECK_STATUS(fs_copy("notes.txt", "onemore.txt"), NEU_OK);
        CHECK_STATUS(fs_delete("onemore.txt"), NEU_OK);

        for (i = 1; i < created; ++i) {
            sprintf(name, "fill%02d.txt", i);
            CHECK_STATUS(fs_delete(name), NEU_OK);
        }
        CHECK_STATUS(fs_delete("demo-copy.bin"), NEU_OK);
    }

    section("file system: reset restores the demo content");
    fs_shutdown();
    CHECK_STATUS(fs_list(), NEU_ERR_INVALID);
    CHECK_STATUS(fs_init(), NEU_OK);
    CHECK_STATUS(fs_read("demo.bin", &data, &size), NEU_OK);
}

/* ------------------------------------------------------------------ */
/* Process management                                                  */
/* ------------------------------------------------------------------ */

static void test_processes(void)
{
    const void *image = NULL;
    size_t image_size = 0;
    int pid = 0;
    int status;
    int created;

    section("process management");

    process_shutdown();
    CHECK_STATUS(process_init(), NEU_OK);

    CHECK_STATUS(process_list(), NEU_OK);
    CHECK_STATUS(process_stop(1), NEU_ERR_NOT_FOUND);
    CHECK_STATUS(process_stop(0), NEU_ERR_INVALID);
    CHECK_STATUS(process_stop(-4), NEU_ERR_INVALID);

    CHECK_STATUS(fs_read("demo.bin", &image, &image_size), NEU_OK);

    CHECK_STATUS(process_create(NULL, image, image_size, &pid),
                 NEU_ERR_INVALID);
    CHECK_STATUS(process_create("demo.bin", NULL, image_size, &pid),
                 NEU_ERR_INVALID);
    CHECK_STATUS(process_create("demo.bin", image, 0, &pid),
                 NEU_ERR_INVALID);
    CHECK_STATUS(process_create("demo.bin", image, image_size, NULL),
                 NEU_ERR_INVALID);
    CHECK_STATUS(process_create("", image, image_size, &pid),
                 NEU_ERR_INVALID);

    {
        char long_name[NEU_MAX_NAME_LEN + 8];

        fill_name(long_name, sizeof long_name, 'p');
        CHECK_STATUS(process_create(long_name, image, image_size, &pid),
                     NEU_ERR_INVALID);
    }

    pid = -1;
    CHECK_STATUS(process_create("demo.bin", image, image_size, &pid), NEU_OK);
    CHECK(pid == 1);

    CHECK_STATUS(process_create("demo.bin", image, image_size, &pid), NEU_OK);
    CHECK(pid == 2);

    CHECK_STATUS(process_list(), NEU_OK);
    CHECK_STATUS(process_stop(1), NEU_OK);
    CHECK_STATUS(process_stop(1), NEU_OK); /* already stopped, still fine */
    CHECK_STATUS(process_stop(99), NEU_ERR_NOT_FOUND);
    CHECK_STATUS(process_list(), NEU_OK);

    /* Fill the process table. */
    created = 2;
    for (;;) {
        status = process_create("demo.bin", image, image_size, &pid);
        if (status == NEU_ERR_FULL) {
            break;
        }
        if (status != NEU_OK) {
            ++failures;
            printf("  FAIL unexpected create status %d (%s)\n", status,
                   neu_status_string(status));
            break;
        }
        ++created;
    }
    CHECK(created == NEU_MAX_PROCESSES);
    CHECK_STATUS(process_create("demo.bin", image, image_size, &pid),
                 NEU_ERR_FULL);
}

/* ------------------------------------------------------------------ */
/* NeuBoot                                                             */
/* ------------------------------------------------------------------ */

static void test_neuboot(void)
{
    const void *image = NULL;
    size_t image_size = 0;
    char long_name[NEU_MAX_NAME_LEN + 8];

    section("boot loader: rejected images");

    process_shutdown();
    CHECK_STATUS(process_init(), NEU_OK);

    CHECK_STATUS(neuboot_run(NULL), NEU_ERR_INVALID);
    CHECK_STATUS(neuboot_run(""), NEU_ERR_INVALID);

    fill_name(long_name, sizeof long_name, 'n');
    CHECK_STATUS(neuboot_run(long_name), NEU_ERR_INVALID);

    CHECK_STATUS(neuboot_run("missing.bin"), NEU_ERR_NOT_FOUND);
    CHECK_STATUS(neuboot_run("empty.bin"), NEU_ERR_INVALID);
    CHECK_STATUS(neuboot_run("bad.bin"), NEU_ERR_INVALID);
    CHECK_STATUS(neuboot_run("trunc.bin"), NEU_ERR_INVALID);
    CHECK_STATUS(neuboot_run("sys.bin"), NEU_ERR_INVALID);
    CHECK_STATUS(neuboot_run("notes.txt"), NEU_ERR_INVALID);
    CHECK_STATUS(process_list(), NEU_OK); /* still empty: nothing was created */

    section("boot loader: successful load");

    CHECK_STATUS(neuboot_run("demo.bin"), NEU_OK);
    CHECK_STATUS(process_list(), NEU_OK);

    section("boot loader: the process owns a copy of the image");

    CHECK_STATUS(fs_read("demo.bin", &image, &image_size), NEU_OK);
    CHECK_STATUS(fs_delete("demo.bin"), NEU_OK);
    CHECK_STATUS(neuboot_run("demo.bin"), NEU_ERR_NOT_FOUND);
    CHECK_STATUS(process_list(), NEU_OK); /* earlier process is unaffected */

    fs_shutdown();
    CHECK_STATUS(fs_init(), NEU_OK); /* demo.bin is back */

    section("boot loader: guest session is denied");

    use_user("guest");
    CHECK(strcmp(security_current_user(), "guest") == 0);
    CHECK_STATUS(security_check("run", "demo.bin"), NEU_ERR_PERMISSION);
    CHECK_STATUS(neuboot_run("demo.bin"), NEU_ERR_PERMISSION);
    CHECK_STATUS(fs_delete("notes.txt"), NEU_ERR_PERMISSION);
    CHECK_STATUS(fs_list(), NEU_OK);

    section("boot loader: admin session may modify protected files");
    use_user("admin");
    CHECK(strcmp(security_current_user(), "admin") == 0);
    CHECK_STATUS(security_check("delete", "sys.bin"), NEU_OK);
    CHECK_STATUS(fs_copy("notes.txt", "admin-copy.txt"), NEU_OK);

    use_user("student");
}

/* ------------------------------------------------------------------ */

int main(void)
{
    printf("NeuMiniOS tests (version %s)\n", NEU_VERSION);

    if (fs_init() != NEU_OK || security_init() != NEU_OK ||
        process_init() != NEU_OK || neuboot_init() != NEU_OK) {
        fputs("Error: subsystem initialisation failed.\n", stderr);
        return EXIT_FAILURE;
    }

    test_image_format();
    test_security();
    test_file_system();
    test_processes();
    test_neuboot();

    neuboot_shutdown();
    process_shutdown();
    security_shutdown();
    fs_shutdown();

    printf("\n%d checks, %d failure(s).\n", checks, failures);
    if (failures != 0) {
        puts("TEST RESULT: FAIL");
        return EXIT_FAILURE;
    }

    puts("TEST RESULT: PASS");
    return EXIT_SUCCESS;
}
