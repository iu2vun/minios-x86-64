#ifndef PIC_H
#define PIC_H

#include "types.h"

void pic_remap(void);          /* remap to vectors 0x20..0x2F */
void pic_eoi(u8 irq);
void pic_set_mask(u8 irq);
void pic_clear_mask(u8 irq);

#endif
