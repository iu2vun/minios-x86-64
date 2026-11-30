#include "types.h"
#include "io.h"
#include "idt.h"
#include "timer.h"
#include "vga.h"

static volatile u64 ticks = 0;

static void itoa2(char *p, u32 v) { p[0] = '0' + (v / 10) % 10; p[1] = '0' + v % 10; }

/* draw HH:MM:SS in the top-right corner without touching the shell cursor */
static void draw_clock(void) {
    u64 s = ticks / TIMER_HZ;
    u32 hh = (u32)((s / 3600) % 100);
    u32 mm = (u32)((s / 60) % 60);
    u32 ss = (u32)(s % 60);
    char buf[] = "up 00:00:00";
    itoa2(buf + 3, hh);
    itoa2(buf + 6, mm);
    itoa2(buf + 9, ss);
    vga_write_at(0, 80 - 11, buf, VGA_COLOR(0x0B, 0x00)); /* cyan */
}

static void timer_irq(registers_t *r) {
    (void)r;
    ticks++;
    if (ticks % TIMER_HZ == 0) draw_clock();
}

u64 timer_ticks(void)   { return ticks; }
u64 timer_seconds(void) { return ticks / TIMER_HZ; }

void timer_init(void) {
    u32 divisor = 1193182u / TIMER_HZ;
    outb(0x43, 0x36);                       /* ch0, lo/hi, mode 3 */
    outb(0x40, (u8)(divisor & 0xFF));
    outb(0x40, (u8)((divisor >> 8) & 0xFF));
    irq_install(0, timer_irq);
    draw_clock();
}
