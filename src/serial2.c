#include "types.h"
#include "io.h"
#include "idt.h"
#include "pic.h"
#include "serial2.h"

#define COM2 0x2F8

#define RX_SIZE 1024
static volatile u8  rx_buf[RX_SIZE];
static volatile u32 rx_head = 0, rx_tail = 0;

static int tx_empty(void) { return inb(COM2 + 5) & 0x20; }

void serial2_putc(char c) {
    while (!tx_empty()) { }
    outb(COM2, (u8)c);
}

void serial2_write(const char *s) { while (*s) serial2_putc(*s++); }

int serial2_getc(void) {
    if (rx_tail == rx_head) return -1;
    u8 c = rx_buf[rx_tail];
    rx_tail = (rx_tail + 1) % RX_SIZE;
    return c;
}

static void serial2_irq(registers_t *r) {
    (void)r;
    /* drain everything the UART has buffered */
    while (inb(COM2 + 5) & 0x01) {
        u8 c = inb(COM2);
        u32 next = (rx_head + 1) % RX_SIZE;
        if (next != rx_tail) { rx_buf[rx_head] = c; rx_head = next; }
    }
}

void serial2_init(void) {
    rx_head = rx_tail = 0;
    outb(COM2 + 1, 0x00);     /* IER off while configuring */
    outb(COM2 + 3, 0x80);     /* DLAB */
    outb(COM2 + 0, 0x01);     /* 115200 baud: divisor low  */
    outb(COM2 + 1, 0x00);     /* divisor high              */
    outb(COM2 + 3, 0x03);     /* 8N1 */
    outb(COM2 + 2, 0xC7);     /* FIFO enable/clear */
    outb(COM2 + 4, 0x0B);     /* OUT2 + RTS/DTR (OUT2 gates IRQ) */
    outb(COM2 + 1, 0x01);     /* enable "data available" interrupt */

    irq_install(3, serial2_irq);
    pic_clear_mask(3);        /* unmask IRQ3 on the PIC */
}
