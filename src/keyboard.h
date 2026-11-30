#ifndef KEYBOARD_H
#define KEYBOARD_H

/* special keys returned by keyboard_getchar() (above ASCII range) */
enum {
    KEY_UP = 0x100, KEY_DOWN, KEY_LEFT, KEY_RIGHT,
    KEY_F5, KEY_ESC = 27
};

void keyboard_init(void);
int  keyboard_getchar(void);     /* blocks; returns ASCII byte or KEY_* */
int  keyboard_trygetchar(void);  /* non-blocking; -1 if no key available */

#endif
