#ifndef IDT_H
#define IDT_H

#include "types.h"

typedef struct {
    u64 r15, r14, r13, r12, r11, r10, r9, r8;
    u64 rbp, rdi, rsi, rdx, rcx, rbx, rax;
    u64 vector, error_code;
    u64 rip, cs, rflags, rsp, ss;
} registers_t;

typedef void (*irq_handler_t)(registers_t *);

void idt_init(void);
void irq_install(u8 irq, irq_handler_t handler);   /* irq 0..15 */

#endif
