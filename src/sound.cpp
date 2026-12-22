#include "sound.h"
#include <stdint.h>
#include "in.h"
#include "logger.h"
#include "tools.h"
static void speaker_play(const uint32_t freq) {
    if (freq == 0) return;
    const uint32_t divisor = 1193182 / freq;
    outb(0x43, 0xB6);
    outb(0x42, divisor & 0xFF);
    outb(0x42, (divisor >> 8) & 0xFF);
    if (const uint8_t tmp = inb(0x61); (tmp & 3) != 3)
        outb(0x61, tmp | 3);
}
static void speaker_stop() {
    outb(0x61, inb(0x61) & 0xFC);
}
void beep(const uint32_t freq, const uint32_t ms) {
    speaker_play(freq);
    sleep_ms(ms);
    speaker_stop();
}