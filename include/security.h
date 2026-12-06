#ifndef NEU_SECURITY_H
#define NEU_SECURITY_H

int security_init(void);
void security_shutdown(void);

/* Return NEU_OK when the operation is allowed, otherwise an error code. */
int security_check(const char *operation, const char *resource);
const char *security_current_user(void);

#endif
