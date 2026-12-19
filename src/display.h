#pragma once
#include <stdint.h>
void plot_pixel(uint64_t x, uint64_t y, uint32_t col);
void write_char(uint64_t x, uint64_t y, const uint8_t character[8], uint32_t col, uint64_t scale = 1);
void write(uint64_t x, uint64_t y, const char *s, uint32_t col, uint64_t scale = 1);
bool display_ready();
void clear(uint64_t color);
uint64_t get_height();
uint64_t get_width();