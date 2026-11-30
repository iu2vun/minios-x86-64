#ifndef SERIAL2_H
#define SERIAL2_H

#include "types.h"

/* COM2 (0x2F8, IRQ3): the link to the device under configuration. */
void serial2_init(void);
void serial2_putc(char c);
void serial2_write(const char *s);
int  serial2_getc(void);        /* returns byte 0..255, or -1 if empty */

#endif
