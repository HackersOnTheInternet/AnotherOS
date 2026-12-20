// Keyboard :>
#include <stdint.h>
#include "in.h"
#include "keyboard.h"
#include "logger.h"
// Keys
static const char keys[] = "\0\x1B""1234567890-=\b\tqwertyuiop[]\n\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ";
static const char keys_shift[] ="\0\x1B""!@#$%^&*()_+\b\tQWERTYUIOP{}\n\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ";
static bool shift_l = false;
static bool shift_r = false;
static bool caps = false;
static bool extended = false;
static bool kb_wait_write() {
    for (uint32_t i = 0; i < 100000; i++)
        if (!(inb(0x64) & 2)) return true;
    return false;
}
static bool kb_wait_ack() {
    for (uint32_t i = 0; i < 100000; i++) {
        if (inb(0x64) & 1) {
            if (inb(0x60) == 0xFA) return true;
        }
    }
    return false;
}
static bool kb_send(uint8_t b) {
    if (!kb_wait_write()) return false;
    outb(0x60, b);
    return kb_wait_ack();
}
void update_leds() {
    if (!kb_send(0xED)) return;
    kb_send(caps ? 0x04 : 0x00);
}
// To char
static char to_char(uint8_t pk) {
    if (pk >= sizeof(keys) - 1) return 0;
    char base = keys[pk];
    bool shift = shift_l || shift_r;
    bool is_letter = (base >= 'a' && base <= 'z');
    bool use_upper = is_letter ? (shift != caps) : shift;
    return use_upper ? keys_shift[pk] : base;
}
// WFK :/
uint8_t get_key() {
    for (uint8_t i = 0; i < 5; i++) {
        if (!(inb(0x64) & 1)) continue;
        uint8_t pk = inb(0x60);
        if (pk == 0xE0) { extended = true; continue; }
        bool release = pk & 0x80;
        uint8_t code = pk & 0x7F;
        if (extended) {
            extended = false;
            if (release) continue;
            switch (code) {
                case 0x1C: return '\n';
                case 0x48: return KEY_UP;
                case 0x50: return KEY_DOWN;
                case 0x4B: return KEY_LEFT;
                case 0x4D: return KEY_RIGHT;
                default:   continue;
            }
        }
        if (code == 0x2A) { shift_l = !release; continue; }
        if (code == 0x36) { shift_r = !release; continue; }
        if (code == 0x3A) {
            if (!release) { caps = !caps; update_leds(); }
            continue;
        }
        if (release) continue;
        char c = to_char(code);
        if (c) return c;
    }
    return 0x00;
}
char wfk() {
    while (true) {
        if (!(inb(0x64) & 1)) continue;
        uint8_t pk = inb(0x60);
        if (pk == 0xE0) { extended = true; continue; }
        bool release = pk & 0x80;
        uint8_t code = pk & 0x7F;
        if (extended) {
            extended = false;
            if (release) continue;
            switch (code) {
                case 0x1C: return '\n';
                case 0x48: return KEY_UP;
                case 0x50: return KEY_DOWN;
                case 0x4B: return KEY_LEFT;
                case 0x4D: return KEY_RIGHT;
                default:   continue;
            }
        }
        if (code == 0x2A) { shift_l = !release; continue; }
        if (code == 0x36) { shift_r = !release; continue; }
        if (code == 0x3A) {
            if (!release) { caps = !caps; update_leds(); }
            continue;
        }
        if (release) continue;
        char c = to_char(code);
        if (c) return c;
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