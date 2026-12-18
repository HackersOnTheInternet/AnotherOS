// Jus some tools :/
#include "tools.h"
#include "logger.h"
#include "stdint.h"
#include "stddef.h"
#include "in.h"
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
volatile uint64_t system_ticks = 0;
extern "C" void timer_irq_handler() {
    system_ticks++;
}
void sleep_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms; ++i) {
        uint8_t port61 = inb(0x61);
        outb(0x61, (port61 & 0xFD) | 0x01);
        outb(0x43, 0xB0);
        uint16_t count = 1193;
        outb(0x42, static_cast<uint8_t>(count & 0xFF));
        outb(0x42, static_cast<uint8_t>((count >> 8) & 0xFF));
        port61 = inb(0x61);
        outb(0x61, port61 & 0xFE);
        outb(0x61, port61 | 0x01);
        while ((inb(0x61) & 0x20) == 0) {
            asm volatile ("pause");
        }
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