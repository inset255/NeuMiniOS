#include "security.h"
#include "neu_common.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * A deliberately small, explicit security model.
 *
 * Permissions are bit flags; a session has one user; operations need a set of
 * bits; a few resources are additionally "protected" and may only be modified
 * by an admin session. There is no authentication yet: the session user comes
 * from the NEUMINIOS_USER environment variable and defaults to "student".
 * When the Security owner adds a login command, only security_init() and the
 * user table below need to change.
 */

#define SEC_READ 0x01u
#define SEC_WRITE 0x02u
#define SEC_EXEC 0x04u
#define SEC_ADMIN 0x08u

typedef struct SecurityUser {
    const char *name;
    unsigned int permissions;
} SecurityUser;

typedef struct SecurityRule {
    const char *operation;
    unsigned int required;
} SecurityRule;

static const SecurityUser users[] = {
    {"student", SEC_READ | SEC_WRITE | SEC_EXEC},
    {"guest", SEC_READ},
    {"admin", SEC_READ | SEC_WRITE | SEC_EXEC | SEC_ADMIN},
};

/* Operations named by docs/INTERFACES.md. */
static const SecurityRule rules[] = {
    {"list", SEC_READ},
    {"view", SEC_READ},
    {"plist", SEC_READ},
    {"copy", SEC_WRITE},
    {"delete", SEC_WRITE},
    {"rename", SEC_WRITE},
    {"run", SEC_EXEC},
    {"stop", SEC_EXEC},
};

/* Resources no ordinary session may delete, rename or overwrite. */
static const char *const protected_resources[] = {
    "sys.bin",
    "kernel.bin",
};

static const SecurityUser *current_user = NULL;
static int security_ready = 0;

static const SecurityUser *find_user(const char *name)
{
    size_t i;

    for (i = 0; i < sizeof users / sizeof users[0]; ++i) {
        if (strcmp(users[i].name, name) == 0) {
            return &users[i];
        }
    }

    return NULL;
}

static const SecurityRule *find_rule(const char *operation)
{
    size_t i;

    for (i = 0; i < sizeof rules / sizeof rules[0]; ++i) {
        if (strcmp(rules[i].operation, operation) == 0) {
            return &rules[i];
        }
    }

    return NULL;
}

static int is_protected(const char *resource)
{
    size_t i;

    for (i = 0; i < sizeof protected_resources / sizeof protected_resources[0];
         ++i) {
        if (strcmp(protected_resources[i], resource) == 0) {
            return 1;
        }
    }

    return 0;
}

int security_init(void)
{
    const char *requested = getenv("NEUMINIOS_USER");
    const SecurityUser *user;

    security_ready = 0;
    current_user = NULL;

    if (requested == NULL || requested[0] == '\0') {
        requested = "student";
    }

    user = find_user(requested);
    if (user == NULL) {
        printf("[SEC] Unknown user '%s'; falling back to 'student'.\n",
               requested);
        user = find_user("student");
    }
    if (user == NULL) {
        return NEU_ERR_INVALID;
    }

    current_user = user;
    security_ready = 1;
    printf("[SEC] Session user: %s\n", current_user->name);
    return NEU_OK;
}

void security_shutdown(void)
{
    security_ready = 0;
    current_user = NULL;
}

int security_check(const char *operation, const char *resource)
{
    const SecurityRule *rule;

    if (!security_ready || current_user == NULL) {
        return NEU_ERR_INVALID;
    }
    if (operation == NULL || operation[0] == '\0') {
        return NEU_ERR_INVALID;
    }

    rule = find_rule(operation);
    if (rule == NULL) {
        return NEU_ERR_INVALID;
    }

    if ((current_user->permissions & rule->required) != rule->required) {
        return NEU_ERR_PERMISSION;
    }

    if (resource != NULL && (rule->required & SEC_WRITE) != 0u &&
        is_protected(resource) &&
        (current_user->permissions & SEC_ADMIN) == 0u) {
        return NEU_ERR_PERMISSION;
    }

    return NEU_OK;
}

const char *security_current_user(void)
{
    return current_user != NULL ? current_user->name : "nobody";
}
