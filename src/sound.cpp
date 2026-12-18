#include "sound.h"
#include <stdint.h>
#include "in.h"
#include "logger.h"
#include "tools.h"
void speaker_play(uint32_t freq) {
    if (freq == 0) return;
    uint32_t divisor = 1193182 / freq;
    outb(0x43, 0xB6);
    outb(0x42, divisor & 0xFF);
    outb(0x42, (divisor >> 8) & 0xFF);
    uint8_t tmp = inb(0x61);
    if ((tmp & 3) != 3)
        outb(0x61, tmp | 3);
}
void speaker_stop() {
    outb(0x61, inb(0x61) & 0xFC);
}
void beep(uint32_t freq, uint32_t ms) {
    speaker_play(freq);
    sleep_ms(ms);
    speaker_stop();
}