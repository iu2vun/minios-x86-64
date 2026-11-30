#include "types.h"
#include "io.h"
#include "pic.h"

#define PIC1      0x20
#define PIC1_DATA 0x21
#define PIC2      0xA0
#define PIC2_DATA 0xA1
#define EOI       0x20

void pic_remap(void) {
    outb(PIC1, 0x11); outb(PIC2, 0x11);     /* start init (cascade) */
    outb(PIC1_DATA, 0x20);                  /* master offset -> 0x20 */
    outb(PIC2_DATA, 0x28);                  /* slave offset  -> 0x28 */
    outb(PIC1_DATA, 0x04);                  /* slave on IRQ2 */
    outb(PIC2_DATA, 0x02);
    outb(PIC1_DATA, 0x01); outb(PIC2_DATA, 0x01); /* 8086 mode */

    /* mask everything except IRQ0 (timer) and IRQ1 (keyboard) */
    outb(PIC1_DATA, 0xFC);
    outb(PIC2_DATA, 0xFF);
}

void pic_eoi(u8 irq) {
    if (irq >= 8) outb(PIC2, EOI);
    outb(PIC1, EOI);
}

void pic_set_mask(u8 irq) {
    u16 port = (irq < 8) ? PIC1_DATA : PIC2_DATA;
    if (irq >= 8) irq -= 8;
    outb(port, inb(port) | (1 << irq));
}

void pic_clear_mask(u8 irq) {
    u16 port = (irq < 8) ? PIC1_DATA : PIC2_DATA;
    if (irq >= 8) irq -= 8;
    outb(port, inb(port) & ~(1 << irq));
}
