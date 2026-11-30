#include "types.h"
#include "kprintf.h"
#include "serial.h"
#include "vga.h"

typedef __builtin_va_list va_list;
#define va_start(ap, last) __builtin_va_start(ap, last)
#define va_arg(ap, type)   __builtin_va_arg(ap, type)
#define va_end(ap)         __builtin_va_end(ap)

void kputc(char c) {
    if (c == '\n') serial_putc('\r');
    serial_putc(c);
    vga_putc(c);
}

void kputs(const char *s) { while (*s) kputc(*s++); }

static void print_uint(u64 v, u32 base, int upper, int width, char pad) {
    char buf[32];
    const char *d = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    int i = 0;
    if (v == 0) buf[i++] = '0';
    while (v) { buf[i++] = d[v % base]; v /= base; }
    while (i < width) buf[i++] = pad;
    while (i--) kputc(buf[i]);
}

static void print_int(s64 v, int width, char pad) {
    if (v < 0) { kputc('-'); print_uint((u64)(-v), 10, 0, width ? width - 1 : 0, pad); }
    else print_uint((u64)v, 10, 0, width, pad);
}

void kprintf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    for (; *fmt; fmt++) {
        if (*fmt != '%') { kputc(*fmt); continue; }
        fmt++;
        char pad = ' ';
        int width = 0;
        if (*fmt == '0') { pad = '0'; fmt++; }
        while (*fmt >= '0' && *fmt <= '9') { width = width * 10 + (*fmt - '0'); fmt++; }
        switch (*fmt) {
            case 'c': kputc((char)va_arg(ap, int)); break;
            case 's': { const char *s = va_arg(ap, const char *); kputs(s ? s : "(null)"); break; }
            case 'd': case 'i': print_int(va_arg(ap, int), width, pad); break;
            case 'u': print_uint(va_arg(ap, unsigned int), 10, 0, width, pad); break;
            case 'x': print_uint(va_arg(ap, unsigned int), 16, 0, width, pad); break;
            case 'X': print_uint(va_arg(ap, unsigned int), 16, 1, width, pad); break;
            case 'l': {
                fmt++;
                if (*fmt == 'u') print_uint(va_arg(ap, u64), 10, 0, width, pad);
                else if (*fmt == 'x') print_uint(va_arg(ap, u64), 16, 0, width, pad);
                else if (*fmt == 'X') print_uint(va_arg(ap, u64), 16, 1, width, pad);
                else if (*fmt == 'd') print_int(va_arg(ap, s64), width, pad);
                else kputc('l');
                break;
            }
            case 'p': kputs("0x"); print_uint((u64)va_arg(ap, void *), 16, 0, 16, '0'); break;
            case '%': kputc('%'); break;
            default: kputc('%'); kputc(*fmt); break;
        }
    }
    va_end(ap);
}
