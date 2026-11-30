#include "types.h"
#include "vga.h"
#include "serial.h"
#include "kprintf.h"
#include "idt.h"
#include "pic.h"
#include "timer.h"
#include "keyboard.h"
#include "serial2.h"
#include "shell.h"

#define MULTIBOOT_BOOTLOADER_MAGIC 0x2BADB002

void kmain(u64 mb_info, u64 mb_magic) {
    (void)mb_info;

    serial_init();
    vga_init();

    kprintf("========================================\n");
    kprintf(" MiniOS x86-64\n");
    kprintf("========================================\n");
    kprintf("[boot] long mode + VGA + serial OK\n");
    kprintf("[boot] multiboot magic %s\n",
            ((u32)mb_magic == MULTIBOOT_BOOTLOADER_MAGIC) ? "OK" : "??");

    idt_init();        kprintf("[init] IDT\n");
    pic_remap();       kprintf("[init] PIC remapped (0x20-0x2F)\n");
    timer_init();      kprintf("[init] PIT timer @ %u Hz\n", TIMER_HZ);
    keyboard_init();   kprintf("[init] PS/2 keyboard\n");
    serial2_init();    kprintf("[init] COM2 link (IRQ3) per terminale\n");

    __asm__ volatile("sti");          /* interrupts live -> real-time */

    shell_run();                      /* never returns */
}
