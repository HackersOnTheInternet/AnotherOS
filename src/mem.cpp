#include <stddef.h>

extern "C" {
void *memmove(void *d, const void *s, size_t n) {
    auto *a = (unsigned char *)d; auto *b = (const unsigned char *)s;
    if (a < b) while (n--) *a++ = *b++;
    else while (n--) a[n] = b[n];
    return d;
}
int memcmp(const void *x, const void *y, size_t n) {
    auto *a = (const unsigned char *)x; auto *b = (const unsigned char *)y;
    for (; n--; a++, b++) if (*a != *b) return *a - *b;
    return 0;
}
}