#include "types.h"
#include "io.h"
#include "vga.h"

#define VGA_MEM   ((volatile u16 *)0xB8000)
#define VGA_COLS  80
#define VGA_ROWS  25

static u32 row = 0;
static u32 col = 0;
static u8  attr = 0x0F;          /* white on black */

static u16 cell_attr(char c, u8 a) {
    return (u16)(u8)c | ((u16)a << 8);
}
static u16 cell(char c) { return cell_attr(c, attr); }

static void move_cursor(void) {
    u16 pos = (u16)(row * VGA_COLS + col);
    outb(0x3D4, 0x0F); outb(0x3D5, (u8)(pos & 0xFF));
    outb(0x3D4, 0x0E); outb(0x3D5, (u8)((pos >> 8) & 0xFF));
}

void vga_set_color(u8 a) { attr = a; }
void vga_get_cursor(u32 *r, u32 *c) { *r = row; *c = col; }
void vga_set_cursor(u32 r, u32 c) { row = r; col = c; move_cursor(); }

void vga_clear(void) {
    for (u32 i = 0; i < VGA_COLS * VGA_ROWS; i++) VGA_MEM[i] = cell(' ');
    row = 0; col = 0; move_cursor();
}

static void scroll(void) {
    for (u32 y = 1; y < VGA_ROWS; y++)
        for (u32 x = 0; x < VGA_COLS; x++)
            VGA_MEM[(y - 1) * VGA_COLS + x] = VGA_MEM[y * VGA_COLS + x];
    for (u32 x = 0; x < VGA_COLS; x++)
        VGA_MEM[(VGA_ROWS - 1) * VGA_COLS + x] = cell(' ');
    row = VGA_ROWS - 1;
}

void vga_putc(char c) {
    if (c == '\n') { col = 0; if (++row >= VGA_ROWS) scroll(); move_cursor(); return; }
    if (c == '\r') { col = 0; move_cursor(); return; }
    if (c == '\b') {
        if (col > 0) col--;
        VGA_MEM[row * VGA_COLS + col] = cell(' ');
        move_cursor();
        return;
    }
    if (c == '\t') { u32 n = 4 - (col & 3); while (n--) vga_putc(' '); return; }

    VGA_MEM[row * VGA_COLS + col] = cell(c);
    if (++col >= VGA_COLS) { col = 0; if (++row >= VGA_ROWS) scroll(); }
    move_cursor();
}

void vga_write(const char *s) { while (*s) vga_putc(*s++); }

void vga_write_at(u32 r, u32 c, const char *s, u8 a) {
    u32 i = r * VGA_COLS + c;
    while (*s && i < VGA_COLS * VGA_ROWS) VGA_MEM[i++] = cell_attr(*s++, a);
}

void vga_init(void) { vga_clear(); }
