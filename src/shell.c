#include "types.h"
#include "kprintf.h"
#include "keyboard.h"
#include "timer.h"
#include "vga.h"
#include "io.h"
#include "term.h"
#include "shell.h"

#define LINE_MAX 128

static int streq(const char *a, const char *b) {
    while (*a && *b) { if (*a != *b) return 0; a++; b++; }
    return *a == *b;
}

/* split "cmd arg" into command and the remainder (args). */
static const char *split(char *line, char **arg) {
    char *p = line;
    while (*p && *p != ' ') p++;
    if (*p == ' ') { *p = 0; *arg = p + 1; } else { *arg = p; }
    return line;
}

static void cmd_help(void) {
    kprintf("Comandi disponibili:\n");
    kprintf("  help            questo elenco\n");
    kprintf("  clear           pulisce lo schermo\n");
    kprintf("  echo <testo>    stampa il testo\n");
    kprintf("  uptime          tempo dall'avvio\n");
    kprintf("  ticks           tick del timer (PIT @ %u Hz)\n", TIMER_HZ);
    kprintf("  color <0-15>    colore del testo\n");
    kprintf("  about           informazioni\n");
    kprintf("  term            terminale seriale COM2 (config firmware live)\n");
    kprintf("  reboot          riavvia la macchina\n");
}

static void cmd_uptime(void) {
    u64 s = timer_seconds();
    kprintf("uptime: %luh %lum %lus (%lu tick)\n",
            (s / 3600) % 100, (s / 60) % 60, s % 60, timer_ticks());
}

static void cmd_color(const char *arg) {
    int v = 0, any = 0;
    while (*arg >= '0' && *arg <= '9') { v = v * 10 + (*arg - '0'); arg++; any = 1; }
    if (!any || v > 15) { kprintf("uso: color <0-15>\n"); return; }
    vga_set_color(VGA_COLOR((u8)v, 0x00));
    kprintf("colore impostato a %d\n", v);
}

static void cmd_reboot(void) {
    kprintf("reboot...\n");
    u8 t = 0x02;
    while (t & 0x02) t = inb(0x64);
    outb(0x64, 0xFE);                  /* pulse CPU reset line via 8042 */
    for (;;) __asm__ volatile("hlt");
}

static void dispatch(char *line) {
    char *arg;
    const char *cmd = split(line, &arg);
    if (!*cmd) return;

    if (streq(cmd, "help"))        cmd_help();
    else if (streq(cmd, "clear"))  vga_clear();
    else if (streq(cmd, "echo"))   kprintf("%s\n", arg);
    else if (streq(cmd, "uptime")) cmd_uptime();
    else if (streq(cmd, "ticks"))  kprintf("%lu\n", timer_ticks());
    else if (streq(cmd, "color"))  cmd_color(arg);
    else if (streq(cmd, "about"))
        kprintf("MiniOS x86-64 - kernel freestanding, terminale real-time.\n"
                "GDT/IDT/PIC/PIT/PS-2 attivi. DE IU2VUN.\n");
    else if (streq(cmd, "term"))   term_run();
    else if (streq(cmd, "reboot")) cmd_reboot();
    else kprintf("comando sconosciuto: %s (prova 'help')\n", cmd);
}

static void prompt(void) {
    vga_set_color(VGA_COLOR(0x0A, 0x00));   /* green prompt */
    kprintf("MiniOS> ");
    vga_set_color(VGA_COLOR(0x0F, 0x00));   /* white input */
}

void shell_run(void) {
    char line[LINE_MAX];
    u32 len = 0;

    kprintf("\nTerminale pronto. Scrivi 'help'.\n\n");
    prompt();

    for (;;) {
        int c = keyboard_getchar();

        if (c == '\n') {
            kputc('\n');
            line[len] = 0;
            dispatch(line);
            len = 0;
            prompt();
        } else if (c == '\b') {
            if (len > 0) { len--; kputc('\b'); }
        } else if (len < LINE_MAX - 1) {
            line[len++] = c;
            kputc(c);                       /* echo */
        }
    }
}
