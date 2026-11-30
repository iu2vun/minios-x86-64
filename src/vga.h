#ifndef VGA_H
#define VGA_H

#include "types.h"

/* color attribute: (background << 4) | foreground */
#define VGA_COLOR(fg, bg) ((u8)((bg) << 4 | (fg)))

void vga_init(void);
void vga_clear(void);
void vga_putc(char c);
void vga_write(const char *s);
void vga_set_color(u8 attr);
void vga_get_cursor(u32 *row, u32 *col);
void vga_set_cursor(u32 row, u32 col);

/* Write a string at an absolute position WITHOUT moving the text cursor.
   Used for the live clock so it never disturbs the shell input line. */
void vga_write_at(u32 row, u32 col, const char *s, u8 attr);

#endif
