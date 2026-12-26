// Jus some tools :/
#include "tools.h"
#include "alloc.h"
#include "logger.h"
#include "stdint.h"
#include "stddef.h"
#include "keyboard.h"
// String equal tool thing
bool streq(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}
// strdup
char *strdup(const char *src) {
    if (!src) return nullptr;
    size_t len = 0;
    while (src[len]) len++;
    auto out = static_cast<char *>(kalloc(len + 1));
    if (!out) return nullptr;
    for (size_t i = 0; i <= len; i++) out[i] = src[i];
    return out;
}
// strlen
extern "C" std::size_t strlen(const char* str) {
    if (!str) return 0;
    std::size_t len = 0;
    while (str[len] != '\0') {
        ++len;
    }
    return len;
}
// String concats
char *concat_n(const size_t count, const char *const *parts) {
    size_t total = 0;
    for (size_t i = 0; i < count; i++) {
        if (!parts[i]) continue;
        for (const char *p = parts[i]; *p; p++) total++;
    }
    const auto out = static_cast<char *>(kalloc(total + 1));
    if (!out) return nullptr;
    char *dst = out;
    for (size_t i = 0; i < count; i++) {
        if (!parts[i]) continue;
        for (const char *p = parts[i]; *p; p++) *dst++ = *p;
    }
    *dst = '\0';
    return out;
}
char *concat(const char *a, const char *b) {
    if (!a) a = "";
    if (!b) b = "";
    size_t la = 0, lb = 0;
    while (a[la]) la++;
    while (b[lb]) lb++;
    const auto out = static_cast<char *>(kalloc(la + lb + 1));
    if (!out) return nullptr;
    for (size_t i = 0; i < la; i++) out[i] = a[i];
    for (size_t i = 0; i < lb; i++) out[la + i] = b[i];
    out[la + lb] = '\0';
    return out;
}
bool abspath(const char *cwd, const char *path, char **out_path) {
    if (!out_path) {qlog("no path\n");return false;}
    *out_path = nullptr;
    if (!path) {qlog("no path2\n");return false;}
    if (!cwd) {qlog("no cwd\n");cwd = "/";}
    const size_t cap = strlen(cwd) + strlen(path) + 3;
    const auto out = static_cast<char *>(kalloc(cap));
    if (!out) {qlog("no out?\n");return false;}
    size_t len = 0;
    const char *src[2] = { *path == '/' ? "" : cwd, path };
    for (int s = 0; s < 2; s++) {
        const char *p = src[s];
        while (*p) {
            while (*p == '/') p++;
            size_t n = 0;
            while (p[n] && p[n] != '/') n++;
            if (n == 2 && p[0] == '.' && p[1] == '.') {
                while (len && out[--len] != '/') {}
            } else if (n && !(n == 1 && p[0] == '.')) {
                out[len++] = '/';
                for (size_t i = 0; i < n; i++) out[len++] = p[i];
            }
            p += n;
        }
    }
    if (!len) out[len++] = '/';
    out[len] = '\0';
    *out_path = out;
    qlog("abspath(OK)\n");
    return true;
}
// argv len
size_t arglen(char** argv) {
    size_t len = 0;
    while (argv[len]) len++;
    return len;
}
// hue
uint32_t hue_to_rgb(const uint8_t h) {
    const uint8_t region = h / 43;
    const uint8_t t = (h - region * 43) * 6;
    const uint8_t q = 255 - t;
    uint8_t r, g, b;
    switch (region) {
        case 0:  r = 255; g = t;   b = 0;   break;
        case 1:  r = q;   g = 255; b = 0;   break;
        case 2:  r = 0;   g = 255; b = t;   break;
        case 3:  r = 0;   g = q;   b = 255; break;
        case 4:  r = t;   g = 0;   b = 255; break;
        default: r = 255; g = 0;   b = q;   break;
    }
    return (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | b;
}
// splitery
char **split(const char *str, const char delimiter, size_t *out_count) {
    if (out_count) *out_count = 0;
    if (!str) return nullptr;
    size_t count = 0, chars = 0;
    for (const char *p = str; *p; ) {
        while (*p == delimiter) p++;
        if (!*p) break;
        count++;
        while (*p && *p != delimiter) { p++; chars++; }
        chars++;
    }
    const size_t ptr_bytes = (count + 1) * sizeof(char *);
    const auto tokens = static_cast<char **>(kalloc(ptr_bytes + chars));
    if (!tokens) return nullptr;
    char *data = reinterpret_cast<char *>(tokens) + ptr_bytes;
    size_t n = 0;
    for (const char *p = str; *p; ) {
        while (*p == delimiter) p++;
        if (!*p) break;
        tokens[n++] = data;
        while (*p && *p != delimiter) *data++ = *p++;
        *data++ = '\0';
    }
    tokens[n] = nullptr;
    if (out_count) *out_count = count;
    return tokens;
}
bool parse_int(const char *s, const int base, int64_t *out) {
    if (!s || !out || base < 2 || base > 16) return false;
    bool negative = false;
    if (*s == '-') { negative = true; s++; }
    else if (*s == '+') { s++; }
    if (base == 16 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2;
    if (!*s) return false;
    uint64_t val = 0;
    for (; *s; s++) {
        int d;
        if (*s >= '0' && *s <= '9')      d = *s - '0';
        else if (*s >= 'a' && *s <= 'f') d = *s - 'a' + 10;
        else if (*s >= 'A' && *s <= 'F') d = *s - 'A' + 10;
        else return false;
        if (d >= base) return false;
        if (val > (UINT64_MAX - d) / base) return false;
        val = val * base + d;
    }
    if (negative) {
        if (val > static_cast<uint64_t>(INT64_MAX) + 1) return false;
        *out = static_cast<int64_t>(0 - val);
    } else if (base == 10) {
        if (val > static_cast<uint64_t>(INT64_MAX)) return false;
        *out = static_cast<int64_t>(val);
    } else {
        *out = static_cast<int64_t>(val);
    }
    return true;
}
bool parse_int(const char *s, int64_t *out) {
    return parse_int(s, 10, out);
}
static void io_wait() { outb(0x80, 0); }
void pic_remap() {
    outb(0x20, 0x11); io_wait();
    outb(0xA0, 0x11); io_wait();
    outb(0x21, 0x20); io_wait();
    outb(0xA1, 0x28); io_wait();
    outb(0x21, 0x04); io_wait();
    outb(0xA1, 0x02); io_wait();
    outb(0x21, 0x01); io_wait();
    outb(0xA1, 0x01); io_wait();
    outb(0x21, 0xFE);
    outb(0xA1, 0xFF);
}
static volatile uint64_t g_ticks = 0;
static constexpr uint32_t TIMER_HZ = 1000;
void pit_init() {
    constexpr uint16_t divisor = 1193182 / TIMER_HZ;
    outb(0x43, 0x36);
    outb(0x40, divisor & 0xFF);
    outb(0x40, divisor >> 8);
}
namespace {
    struct __attribute__((packed)) IdtEntry {
        uint16_t offset_low;
        uint16_t selector;
        uint8_t  ist;
        uint8_t  type_attr;
        uint16_t offset_mid;
        uint32_t offset_high;
        uint32_t zero;
    };
    struct __attribute__((packed)) IdtPtr {
        uint16_t limit;
        uint64_t base;
    };
}
static IdtEntry idt[256];
void idt_set_gate(uint8_t vec, void* handler) {
    uint64_t addr = reinterpret_cast<uint64_t>(handler);
    uint16_t cs;
    asm volatile ("mov %%cs, %0" : "=r"(cs));
    idt[vec].offset_low  = addr & 0xFFFF;
    idt[vec].selector    = cs;
    idt[vec].ist         = 0;
    idt[vec].type_attr   = 0x8E;
    idt[vec].offset_mid  = (addr >> 16) & 0xFFFF;
    idt[vec].offset_high = addr >> 32;
    idt[vec].zero        = 0;
}
void idt_load() {
    IdtPtr ptr { .limit = sizeof(idt) - 1, .base = reinterpret_cast<uint64_t>(&idt[0]) };
    asm volatile ("lidt %0" : : "m"(ptr));
}
static void timer_tick() { g_ticks = g_ticks + 1; }
struct InterruptFrame;
__attribute__((interrupt))
static void irq0_handler(InterruptFrame*) {
    timer_tick();
    outb(0x20, 0x20);
}
void sleep_ms(uint32_t ms) {
    uint64_t target = g_ticks + ms;
    while (g_ticks < target) {
        asm volatile ("hlt");
    }
}
void sleep_seconds(const uint64_t seconds) {
    sleep_ms(seconds * 1000);
}
char *itoa(const int64_t value, const int base) {
    if (base < 2 || base > 16) return nullptr;
    char tmp[66];
    char *p = tmp + sizeof(tmp);
    *--p = '\0';
    bool negative = false;
    uint64_t uval;
    if (value < 0 && base == 10) {
        negative = true;
        uval = static_cast<uint64_t>(-(value + 1)) + 1;
    } else {
        uval = static_cast<uint64_t>(value);
    }
    do {
        const uint64_t rem = uval % base;
        *--p = rem < 10 ? '0' + rem : 'a' + (rem - 10);
        uval /= base;
    } while (uval > 0);
    if (negative) *--p = '-';
    const size_t len = tmp + sizeof(tmp) - p;
    const auto out = static_cast<char *>(kalloc(len));
    if (!out) return nullptr;
    for (size_t i = 0; i < len; i++) out[i] = p[i];
    return out;
}
char *itoa(const int64_t value) {
    return itoa(value, 10);
}
void setup_timer() {
    pic_remap();
    idt_set_gate(0x20, reinterpret_cast<void*>(irq0_handler));
    idt_load();
    pit_init();
}
void exitable_sleep(const uint32_t ms, const uint8_t chr) {
    for (uint32_t i = 0; i < ms; i++) {
        if (get_key() == chr) break;
        sleep_ms(1);
    }
}
void exitable_sleep(const uint32_t ms) {
    exitable_sleep(ms,0x1B);
}
uint64_t uptime_ms() {
    return g_ticks;
}