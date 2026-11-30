#include "types.h"
#include "idt.h"
#include "pic.h"
#include "kprintf.h"

struct idt_entry {
    u16 off_lo;
    u16 selector;
    u8  ist;
    u8  type_attr;
    u16 off_mid;
    u32 off_hi;
    u32 zero;
} __attribute__((packed));

struct idt_ptr { u16 limit; u64 base; } __attribute__((packed));

static struct idt_entry idt[256];
static struct idt_ptr idtr;
static irq_handler_t irq_handlers[16];

extern void *isr_stub_table[];      /* 48 entries from isr.asm */

static const char *exc_name(u64 v) {
    static const char *n[] = {
        "Divide Error","Debug","NMI","Breakpoint","Overflow","BOUND Range",
        "Invalid Opcode","Device N/A","Double Fault","Coproc Overrun",
        "Invalid TSS","Segment Not Present","Stack Fault","General Protection",
        "Page Fault","Reserved","x87 FP","Alignment Check","Machine Check",
        "SIMD FP","Virtualization","Control Protection"
    };
    return (v < sizeof(n)/sizeof(n[0])) ? n[v] : "Reserved";
}

static void idt_set(int vec, void *handler, u8 type_attr) {
    u64 h = (u64)handler;
    idt[vec].off_lo    = h & 0xFFFF;
    idt[vec].selector  = 0x08;          /* kernel code from boot GDT */
    idt[vec].ist       = 0;
    idt[vec].type_attr = type_attr;     /* 0x8E = present, ring0, interrupt gate */
    idt[vec].off_mid   = (h >> 16) & 0xFFFF;
    idt[vec].off_hi    = (h >> 32) & 0xFFFFFFFF;
    idt[vec].zero      = 0;
}

void irq_install(u8 irq, irq_handler_t handler) {
    if (irq < 16) irq_handlers[irq] = handler;
}

/* called from isr_common in isr.asm */
void isr_dispatch(registers_t *r) {
    if (r->vector < 32) {
        if (r->vector == 3) return;     /* breakpoint: ignore, keep going */
        kprintf("\n*** CPU EXCEPTION %lu: %s (err=0x%lx) ***\n",
                r->vector, exc_name(r->vector), r->error_code);
        kprintf("    RIP=0x%lx CS=0x%lx RFLAGS=0x%lx\n", r->rip, r->cs, r->rflags);
        kprintf("    system halted.\n");
        for (;;) __asm__ volatile("cli; hlt");
    }

    u8 irq = (u8)(r->vector - 32);
    if (irq_handlers[irq]) irq_handlers[irq](r);
    pic_eoi(irq);
}

void idt_init(void) {
    for (int i = 0; i < 48; i++)
        idt_set(i, isr_stub_table[i], 0x8E);

    idtr.limit = sizeof(idt) - 1;
    idtr.base  = (u64)&idt;
    __asm__ volatile("lidt %0" :: "m"(idtr));
}
