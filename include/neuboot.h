#ifndef NEU_BOOT_H
#define NEU_BOOT_H

int neuboot_init(void);
void neuboot_shutdown(void);

/* Simulated boot loader entry point used by: run <file> */
int neuboot_run(const char *filename);

#endif
