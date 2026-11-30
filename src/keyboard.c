#include "types.h"
#include "io.h"
#include "idt.h"
#include "pic.h"
#include "keyboard.h"

static const char map_lower[128] = {
    0,  27, '1','2','3','4','5','6','7','8','9','0','-','=','\b',
    '\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',
    0,  'a','s','d','f','g','h','j','k','l',';','\'','`',
    0,  '\\','z','x','c','v','b','n','m',',','.','/',  0,
    '*', 0, ' ',
};
static const char map_upper[128] = {
    0,  27, '!','@','#','$','%','^','&','*','(',')','_','+','\b',
    '\t','Q','W','E','R','T','Y','U','I','O','P','{','}','\n',
    0,  'A','S','D','F','G','H','J','K','L',':','"','~',
    0,  '|','Z','X','C','V','B','N','M','<','>','?',  0,
    '*', 0, ' ',
};

#define BUF_SIZE 256
static volatile u16 ring[BUF_SIZE];
static volatile u32 head = 0, tail = 0;
static volatile int shift = 0;
static volatile int extended = 0;       /* last byte was 0xE0 */

static void push(u16 c) {
    u32 next = (head + 1) % BUF_SIZE;
    if (next != tail) { ring[head] = c; head = next; }
}

static void keyboard_irq(registers_t *r) {
    (void)r;
    u8 sc = inb(0x60);

    if (sc == 0xE0) { extended = 1; return; }

    if (extended) {
        extended = 0;
        if (!(sc & 0x80)) {
            switch (sc) {
                case 0x48: push(KEY_UP);    break;
                case 0x50: push(KEY_DOWN);  break;
                case 0x4B: push(KEY_LEFT);  break;
                case 0x4D: push(KEY_RIGHT); break;
                default: break;
            }
        }
        return;
    }

    if (sc == 0x2A || sc == 0x36) { shift = 1; return; }
    if (sc == 0xAA || sc == 0xB6) { shift = 0; return; }
    if (sc == 0x3F) { push(KEY_F5); return; }   /* F5 */
    if (sc & 0x80) return;                        /* release */

    char c = shift ? map_upper[sc] : map_lower[sc];
    if (c) push((u16)(u8)c);
}

int keyboard_getchar(void) {
    for (;;) {
        if (tail != head) {
            u16 c = ring[tail];
            tail = (tail + 1) % BUF_SIZE;
            return (int)c;
        }
        __asm__ volatile("sti; hlt");
    }
}

int keyboard_trygetchar(void) {
    if (tail == head) return -1;
    u16 c = ring[tail];
    tail = (tail + 1) % BUF_SIZE;
    return (int)c;
}

void keyboard_init(void) {
    head = tail = 0; shift = 0; extended = 0;
    irq_install(1, keyboard_irq);
    while (inb(0x64) & 1) inb(0x60);
}
