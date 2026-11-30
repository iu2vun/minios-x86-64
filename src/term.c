#include "types.h"
#include "io.h"
#include "vga.h"
#include "keyboard.h"
#include "serial2.h"
#include "liveconfig.h"
#include "term.h"

#define MEM   ((volatile u16 *)0xB8000)
#define COLS  80
#define ROWS  25

#define CON_TOP   2
#define CON_LINES 11
#define SEP_ROW   (CON_TOP + CON_LINES)      /* 13 */
#define PAN_TITLE (SEP_ROW + 1)              /* 14 */
#define PAN_TOP   (PAN_TITLE + 1)            /* 15 */
#define PAN_LINES 8                          /* 15..22 */
#define STAT_ROW  24

/* colors */
#define C_HEADER VGA_COLOR(0x0F, 0x01)
#define C_CON    VGA_COLOR(0x07, 0x00)
#define C_SEP    VGA_COLOR(0x08, 0x00)
#define C_TITLE  VGA_COLOR(0x0E, 0x00)
#define C_PARAM  VGA_COLOR(0x0F, 0x00)
#define C_RO     VGA_COLOR(0x08, 0x00)
#define C_SEL    VGA_COLOR(0x00, 0x0F)
#define C_STAT   VGA_COLOR(0x0B, 0x00)

static char con[CON_LINES][COLS];
static int  con_row = 0, con_col = 0;
static int  con_dirty = 1, pan_dirty = 1;

static int  sel = 0;
static int  editing = 0;
static char edit[40];
static int  elen = 0;

/* ---- low-level cell write ---- */
static void put(int row, int col, char c, u8 attr) {
    if (row < 0 || row >= ROWS || col < 0 || col >= COLS) return;
    MEM[row * COLS + col] = (u16)(u8)c | ((u16)attr << 8);
}
static void puts_at(int row, int col, const char *s, u8 attr) {
    while (*s && col < COLS) put(row, col++, *s++, attr);
}
static void fill_row(int row, char c, u8 attr) {
    for (int i = 0; i < COLS; i++) put(row, i, c, attr);
}

/* ---- console pane ---- */
static void con_newline(void) {
    con_col = 0;
    if (++con_row >= CON_LINES) {
        for (int y = 1; y < CON_LINES; y++)
            for (int x = 0; x < COLS; x++) con[y - 1][x] = con[y][x];
        for (int x = 0; x < COLS; x++) con[CON_LINES - 1][x] = ' ';
        con_row = CON_LINES - 1;
    }
}
static void con_putc(char c) {
    if (c == '\r') { con_col = 0; return; }
    if (c == '\n') { con_newline(); con_dirty = 1; return; }
    if (c == '\b') { if (con_col > 0) con_col--; con[con_row][con_col] = ' '; con_dirty = 1; return; }
    if ((u8)c < 32 || (u8)c > 126) return;        /* drop other control bytes */
    con[con_row][con_col] = c;
    if (++con_col >= COLS) con_newline();
    con_dirty = 1;
}
static void con_redraw(void) {
    for (int y = 0; y < CON_LINES; y++)
        for (int x = 0; x < COLS; x++)
            put(CON_TOP + y, x, con[y][x], C_CON);
}

/* ---- live config panel ---- */
static void pan_redraw(void) {
    char line[COLS + 1];
    int n = lc_count();
    for (int i = 0; i < PAN_LINES; i++) fill_row(PAN_TOP + i, ' ', C_PARAM);

    for (int i = 0; i < n && i < PAN_LINES; i++) {
        lc_param_t *p = lc_get(i);
        int o = 0;
        line[o++] = (i == sel) ? '>' : ' ';
        line[o++] = ' ';
        for (int k = 0; p->label[k] && o < 18; k++) line[o++] = p->label[k];
        while (o < 18) line[o++] = ' ';
        line[o++] = ':'; line[o++] = ' ';

        const char *val = (editing && i == sel) ? edit : p->value;
        for (int k = 0; val[k] && o < COLS - 14; k++) line[o++] = val[k];
        if (editing && i == sel && o < COLS - 14) line[o++] = '_';
        if (p->unit[0]) { line[o++] = ' '; for (int k = 0; p->unit[k] && o < COLS - 4; k++) line[o++] = p->unit[k]; }
        if (p->readonly) { for (int k = 0; k < 5 && o < COLS - 1; k++) line[o++] = " [RO]"[k]; }
        line[o] = 0;

        u8 a = (i == sel) ? C_SEL : (p->readonly ? C_RO : C_PARAM);
        puts_at(PAN_TOP + i, 0, line, a);
    }
    if (n == 0)
        puts_at(PAN_TOP, 2, "(nessun parametro - premi F5 per GETCFG)", C_RO);
}

/* ---- static chrome + status ---- */
static void draw_frame(void) {
    fill_row(0, ' ', C_HEADER);
    puts_at(0, 1, "MiniOS - Terminale seriale COM2 @ 115200", C_HEADER);
    fill_row(SEP_ROW, '-', C_SEP);
    fill_row(PAN_TITLE, ' ', C_TITLE);
    puts_at(PAN_TITLE, 1, "LIVE CONFIG", C_TITLE);
}
static void draw_status(const char *msg) {
    fill_row(STAT_ROW, ' ', C_STAT);
    puts_at(STAT_ROW, 1, msg, C_STAT);
}

/* ---- helpers ---- */
static void send_str(const char *s) { serial2_write(s); }

static void commit_edit(void) {
    char cmd[80];
    lc_build_set(sel, edit, cmd, sizeof cmd);
    send_str(cmd);
    editing = 0; elen = 0; edit[0] = 0;
    draw_status("SET inviato.  Freccia su/giu, INVIO modifica, F5 GETCFG, ESC esce");
    pan_dirty = 1;
}

static void on_update(void) { pan_dirty = 1; }

void term_run(void) {
    /* reset panes */
    for (int y = 0; y < CON_LINES; y++)
        for (int x = 0; x < COLS; x++) con[y][x] = ' ';
    con_row = con_col = 0;
    sel = 0; editing = 0; elen = 0; edit[0] = 0;
    con_dirty = pan_dirty = 1;

    /* paint background black everywhere except header drawn below */
    for (int r = 1; r < ROWS; r++) fill_row(r, ' ', C_CON);

    lc_set_passthrough(con_putc);
    lc_set_onupdate(on_update);

    draw_frame();
    draw_status("Freccia su/giu = seleziona, INVIO = modifica, F5 = GETCFG, ESC = esci");
    con_redraw();
    pan_redraw();

    send_str("GETCFG\r");        /* ask the device for its schema */

    for (;;) {
        /* 1) drain device bytes */
        int b;
        while ((b = serial2_getc()) >= 0) lc_feed((u8)b);

        /* 2) handle keys (non-blocking) */
        int k;
        while ((k = keyboard_trygetchar()) >= 0) {
            if (editing) {
                if (k == '\n') { commit_edit(); }
                else if (k == KEY_ESC) { editing = 0; elen = 0; edit[0] = 0; pan_dirty = 1;
                    draw_status("Modifica annullata"); }
                else if (k == '\b') { if (elen > 0) { edit[--elen] = 0; pan_dirty = 1; } }
                else if (k >= 32 && k < 127 && elen < (int)sizeof(edit) - 1) {
                    edit[elen++] = (char)k; edit[elen] = 0; pan_dirty = 1;
                }
                continue;
            }
            if (k == KEY_ESC) goto done;
            else if (k == KEY_UP)   { if (sel > 0) { sel--; pan_dirty = 1; } }
            else if (k == KEY_DOWN) { if (sel < lc_count() - 1) { sel++; pan_dirty = 1; } }
            else if (k == KEY_F5)   { send_str("GETCFG\r"); draw_status("GETCFG inviato"); }
            else if (k == '\n') {
                lc_param_t *p = lc_get(sel);
                if (!p) { send_str("\r"); }
                else if (p->readonly) draw_status("Parametro in sola lettura");
                else { editing = 1; elen = 0; edit[0] = 0; pan_dirty = 1;
                       draw_status("Modifica: digita il valore, INVIO conferma, ESC annulla"); }
            }
            else if (k >= 32 && k < 127) { serial2_putc((char)k); }  /* raw typing -> device */
        }

        /* 3) repaint dirty regions */
        if (con_dirty) { con_redraw(); con_dirty = 0; }
        if (pan_dirty) { pan_redraw(); pan_dirty = 0; }

        __asm__ volatile("sti; hlt");   /* sleep until next IRQ (serial/kbd/timer) */
    }

done:
    lc_set_passthrough(0);
    lc_set_onupdate(0);
    vga_clear();
}
