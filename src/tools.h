#pragma once
#include <cstddef>
#include <stdint.h>
bool streq(const char *a, const char *b);
void strcpy(char* dest, const char* src, std::size_t dest_size);
template <std::size_t N>
char* concat(char (&out)[N], const char* from, const char* add);
extern "C" std::size_t strlen(const char* str);
char* concatfixed(char* out, std::size_t out_size, const char* from, const char* add);
bool abspath(const char *cwd, const char *path, char *out, uint64_t limit);
size_t split(char* str, char delimiter, char** out_tokens, size_t max_tokens);
void sleep_ms(uint32_t ms);
void sleep_seconds(uint64_t seconds);
size_t arglen(char** argv);
char* itoa(int64_t value, char* buf, size_t buf_size, int base = 10);
void exitable_sleep(uint32_t ms, uint8_t chr);
void exitable_sleep(uint32_t ms);
void pic_remap();
void pit_init();
void idt_set_gate(uint8_t vec, void* handler);
void idt_load();
void setup_timer();