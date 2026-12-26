#pragma once
#include <cstddef>
#include <stdint.h>
bool streq(const char *a, const char *b);
char *strdup(const char *src);
char *concat_n(size_t count, const char *const *parts);
template <typename... Args>
char *concat_all(Args... args) {
    const char *parts[sizeof...(Args) + 1] = {args...};
    return concat_n(sizeof...(Args), parts);
}
uint32_t hue_to_rgb(uint8_t h);
char *concat(const char *a, const char *b);
extern "C" std::size_t strlen(const char* str);
bool abspath(const char *cwd, const char *path, char **out_path);
char **split(const char *str, char delimiter, size_t *out_count);
void sleep_ms(uint32_t ms);
void sleep_seconds(uint64_t seconds);
size_t arglen(char** argv);
char *itoa(int64_t value, int base);
void exitable_sleep(uint32_t ms, uint8_t chr);
void exitable_sleep(uint32_t ms);
void pic_remap();
void pit_init();
void idt_set_gate(uint8_t vec, void* handler);
void idt_load();
void setup_timer();
char *itoa(int64_t value);
bool parse_int(const char *s, int base, int64_t *out);
bool parse_int(const char *s, int64_t *out);
uint64_t uptime_ms();