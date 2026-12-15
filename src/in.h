#pragma once
#include <stdint.h>
static inline uint8_t inb(uint16_t p) {
    uint8_t v;
    asm volatile("inb %1, %0" : "=a"(v) : "Nd"(p));
    return v;
}
static inline void outl(uint16_t p, uint32_t v) {
    asm volatile("outl %0, %1," : : "a"(v), "Nd"(p));
}
static inline uint32_t inl(uint16_t p) {
    uint32_t v;
    asm volatile("inl %1, %0" : "=a"(v) : "Nd"(p));
    return v;
}
