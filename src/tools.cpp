// Jus some tools :/
#include "tools.h"
#include "logger.h"
#include "stdint.h"
#include "stddef.h"
#include "in.h"
#include "keyboard.h"
// String equal tool thing
bool streq(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}
// strcpy
void strcpy(char* dest, const char* src, size_t dest_size) {
    if (!dest || !src || dest_size == 0) {
        return;
    }
    size_t i = 0;
    while (i < dest_size - 1 && src[i] != '\0') {
        dest[i] = src[i];
        ++i;
    }
    dest[i] = '\0';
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

// String concat

template <size_t N>
char* concat(char (&out)[N], const char* from, const char* add) {
    if constexpr (N == 0) return out;
    size_t i = 0;
    while (from[i] != '\0' && i < N - 1) {
        out[i] = from[i];
        ++i;
    }
    size_t j = 0;
    while (add[j] != '\0' && i < N - 1) {
        out[i] = add[j];
        ++i;
        ++j;
    }
    out[i] = '\0';
    return out;
}
char* concatfixed(char* out, size_t out_size, const char* from, const char* add) {
    if (out_size == 0) return out;
    size_t i = 0;
    while (from[i] != '\0' && i < out_size - 1) {
        out[i] = from[i];
        ++i;
    }
    size_t j = 0;
    while (add[j] != '\0' && i < out_size - 1) {
        out[i] = add[j];
        ++i;
        ++j;
    }
    out[i] = '\0';
    return out;
}
bool abspath(const char *cwd, const char *path, char *out, uint64_t limit) {
    if (limit < 2) return false;
    uint64_t len = 0;
    const char *src[2] = { *path == '/' ? "" : cwd, path };
    for (int s = 0; s < 2; s++) {
        const char *p = src[s];
        while (*p) {
            while (*p == '/') p++;
            uint64_t n = 0;
            while (p[n] && p[n] != '/') n++;
            if (n == 2 && p[0] == '.' && p[1] == '.') {
                while (len && out[--len] != '/') {}
            } else if (n && !(n == 1 && p[0] == '.')) {
                if (n + 2 > limit - len) return false;
                out[len++] = '/';
                for (uint64_t i = 0; i < n; i++) out[len++] = p[i];
            }
            p += n;
        }
    }
    if (!len) out[len++] = '/';
    out[len] = 0;
    return true;
}
// argv len
size_t arglen(char** argv) {
    size_t len = 0;
    while (argv[len++]) len++;
    return len;
}
// splitery
size_t split(char* str, char delimiter, char** out_tokens, size_t max_tokens) {
    if (!out_tokens || max_tokens == 0) {
        return 0;
    }
    for (size_t i = 0; i < max_tokens; ++i) {
        out_tokens[i] = nullptr;
    }
    if (!str) {
        return 0;
    }
    if (str[0] == '\n') return 0;
    if (str[0] == '\0') return 0;
    size_t count = 0;
    char* current = str;
    while (*current != '\0' && count < max_tokens - 1) {
        while (*current == delimiter) {
            ++current;
        }
        if (*current == '\0') {
            qlog("null");
            break;
        }
        out_tokens[count++] = current;
        while (*current != '\0' && *current != delimiter) {
            ++current;
        }
        if (*current == delimiter) {
            *current = '\0';
            ++current;
        }
    }
    return count;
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
    uint16_t divisor = 1193182 / TIMER_HZ;
    outb(0x43, 0x36);
    outb(0x40, divisor & 0xFF);
    outb(0x40, divisor >> 8);
}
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
    IdtPtr ptr { sizeof(idt) - 1, reinterpret_cast<uint64_t>(&idt[0]) };
    asm volatile ("lidt %0" : : "m"(ptr));
}
void timer_tick() { g_ticks = g_ticks + 1; }
struct InterruptFrame;

__attribute__((interrupt))
void irq0_handler(InterruptFrame*) {
    timer_tick();
    outb(0x20, 0x20);
}
void sleep_ms(uint32_t ms) {
    uint64_t target = g_ticks + ms;
    while (g_ticks < target) {
        asm volatile ("hlt");
    }
}
void sleep_seconds(uint64_t seconds) {
    sleep_ms(seconds * 1000);
}
char* itoa(int64_t value, char* buf, size_t buf_size, int base) {
    if (buf_size == 0 || base < 2 || base > 16) {
        return nullptr;
    }
    size_t i = 0;
    bool is_negative = false;
    uint64_t uval;
    if (value < 0 && base == 10) {
        is_negative = true;
        uval = static_cast<uint64_t>(-(value + 1)) + 1;
    } else {
        uval = static_cast<uint64_t>(value);
    }
    do {
        if (i + 1 >= buf_size) {
            buf[0] = '\0';
            return nullptr;
        }
        uint64_t rem = uval % base;
        buf[i++] = (rem < 10) ? ('0' + rem) : ('a' + (rem - 10));
        uval /= base;
    } while (uval > 0);
    if (is_negative) {
        if (i + 1 >= buf_size) {
            buf[0] = '\0';
            return nullptr;
        }
        buf[i++] = '-';
    }
    buf[i] = '\0';
    size_t start = 0;
    size_t end = i - 1;
    while (start < end) {
        char tmp = buf[start];
        buf[start] = buf[end];
        buf[end] = tmp;
        start++;
        end--;
    }

    return buf;
}
template <size_t N>
char* itoa(int64_t value, char (&buf)[N], int base = 10) {
    return itoa(value, buf, N, base);
}
void setup_timer() {
    pic_remap();
    idt_set_gate(0x20, reinterpret_cast<void*>(irq0_handler));
    idt_load();
    pit_init();
}
void exitable_sleep(uint32_t ms, uint8_t chr) {
    for (uint32_t i = 0; i < ms; i++) {
        if (getKey() == chr) break;
        sleep_ms(1);
    }
}
void exitable_sleep(uint32_t ms) {
    exitable_sleep(ms,0x1B);
}