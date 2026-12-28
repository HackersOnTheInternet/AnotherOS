#pragma once
#include "stdint.h"
void gtdtss_linit();
void make_user(uint64_t virt);
[[noreturn]] void enter_r3(uint64_t rip, uint64_t rsp);
struct gdtr {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed));
struct gtd_entry_bits {
    unsigned int limit_low : 16;
    unsigned int base_low : 24;
    unsigned int accessed : 1;
    unsigned int read_write : 1;
    unsigned int confirming_expand_down : 1;
    unsigned int code : 1;
    unsigned int code_data_seg : 1;
    unsigned int DPL : 2;
    unsigned int present : 1;
    unsigned int limit_high : 4;
    unsigned int available : 1;
    unsigned int long_mode : 1;
    unsigned int big: 1;
    unsigned int gran: 1;
    unsigned int base_high: 8;
} __attribute__((packed));
struct tss64 {
    uint32_t reserved0;
    uint64_t rsp[3];
    uint64_t reserved1;
    uint64_t ist[7];
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iomap_base;
} __attribute__((packed));
