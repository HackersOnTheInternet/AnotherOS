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
// Print decls
void print(const char *s, uint32_t color, uint64_t scale);
void print(const char *s);
// Println decls
void println(const char *s, uint32_t color, uint64_t scale);
void println(const char *s);
// set_cur decl
void set_cur(uint64_t x, uint64_t y);
// get_cur_val decl
Cursor get_cur_val();
void enable_capture();
void disable_capture();
char *get_capture();