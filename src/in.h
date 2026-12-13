#pragma once
#include <stdint.h>
static inline uint8_t inb(uint16_t p);
static inline uint8_t inb(uint16_t p) {
    uint8_t v;
    asm volatile("inb %1, %0" : "=a"(v) : "Nd"(p));
    return v;
}