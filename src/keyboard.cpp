// Keyboard :>
#include <stdint.h>
#include "in.h"
#include "keyboard.h"
// Keys
static const char keys[] = "\0\x1B""1234567890-=\b\tqwertyuiop[]\n\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ";
// To char
static char to_char(uint8_t pk) {
    if (pk >= sizeof(keys) - 1) return 0;
    return keys[pk];
}
// WFK :/
char wfk() {
    while (true) {
        if (inb(0x64) & 1) {
            uint8_t pk = inb(0x60);
            if (!(pk & 0x80)) {
                return to_char(pk);
            }
        }
    }
}
// Input
static char inpd[65535] = "";
char *inp(void (*handler)(char *)) {
    uint16_t tkp = 0;
    while (true) {
        char ts = wfk();
        if (ts == '\n') {
            return inpd;
        }
        if (ts == '\b') {
            if (tkp) tkp--;
        }
        if (tkp < sizeof(inpd) - 1) inpd[tkp++] = ts; handler(&ts);
    }
}