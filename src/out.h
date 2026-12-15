#pragma once
#include <stdint.h>
// Cursor decl
struct Cursor {
    uint64_t x;
    uint64_t y;
    bool vis;
};
// Pinit decl
void pinit(uint64_t x, uint64_t y);
// Print decl
void print(const char *s, uint32_t color, uint64_t scale);
// Println decl
void println(const char *s, uint32_t color, uint64_t scale);
// set_cur decl
void set_cur(uint64_t x, uint64_t y);
// get_cur_val decl
Cursor get_cur_val();