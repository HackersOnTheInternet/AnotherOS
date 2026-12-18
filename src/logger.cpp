// Logging agent
#include "out.h"
// log
void log(const char *s, int t) {
    print("[ ", 0x00FFFFFF, 1);
    if (t == 0) print("OK", 0x0000FF00, 1);

    if (t == 1) print("FAIL", 0x00FF0000, 1);

    if (t == 2) print("RUNNING", 0x00FFFF00, 1);

    if (t == 3) print("DONE", 0x0000FF00, 1);

    if (t == 4) print("STARTING", 0x00FFFF00, 1);

    // TODO: Finish log types ^
    print(" ] ", 0x00FFFFFF, 1);
    println(s, 0x00FFFFFF, 1);
}
// linit
void linit() { pinit(20, 20); }
void qlog(const char *s) {
    while (*s)
        asm volatile("outb %0, %1" : : "a"((uint8_t)*s++), "Nd"((uint16_t)0xE9));
}
void outb(uint16_t port, uint8_t val) {
    asm volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}