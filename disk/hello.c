/*
 * hello.c -- the demo program for `run`
 *
 * Coursework Guide S11: "a small program, such as Hello World, to test run".
 *
 * `make` builds this into disk/helloworld. NeuBoot recognises it as an ELF
 * executable when it loads the folder, so `run helloworld` forks a child and
 * execs this program, and the screen shows Hello World.
 *
 * Keep this file plain ASCII: `view hello.c` prints it as text, and a hex
 * dump is not a good demo.
 */

#include <stdio.h>

int main(void)
{
    puts("Hello World");
    return 0;
}
