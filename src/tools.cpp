// Jus some tools :/
#include "tools.h"
// String equal tool thing
bool streq(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}