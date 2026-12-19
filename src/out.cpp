// Yayy io finally :D
#include "out.h"
#include "display.h"
#include <stddef.h>
#include <stdint.h>

#include "alloc.h"
#include "logger.h"
#include "tools.h"
// INIT :O
static uint64_t bx = 0;
static uint64_t by = 0;
static Cursor cur;
static bool capture = false;
static char *captured = strdup("");
// print init func
void pinit(uint64_t x, uint64_t y) {
    bx = x;
    by = y;
    cur.x = bx;
    cur.y = by;
}
// Get Cursor Value
Cursor get_cur_val() {
    Cursor tc = cur;
    return tc;
}
// Set cursor
void set_cur(uint64_t x, uint64_t y) {
    cur.x = x;
    cur.y = y;
}
// PRINT >:)!1!!
void enable_capture() {
    capture = true;
}
void disable_capture() {
    capture = false;
}
char *get_capture() {
    char *fresh = strdup("");
    if (!fresh) return nullptr;
    char *s = captured;
    captured = fresh;
    return s;
}

void print(const char *s, uint32_t color, uint64_t scale) {
    if (!s) return;
    if (s[0] == '\n' && s[1] == '\0') {
        cur.y += 10 * scale;
        cur.x = bx;
        return;
    }
    size_t len = 0;
    while (s[len]) {
        len++;
    }
    if (capture) {
        char *l = concat_all(captured, s, "\n");
        if (l) { kree(captured); captured = l; }
        char *c2 = concat_all("captured ", l, "\n");
        qlog(c2);
        kree(c2);
    } else {
        write(cur.x, cur.y, s, color, scale);
    }
    cur.x += (len * 8) * scale;
}
void println(const char *s, uint32_t color, uint64_t scale) {
    if (!s) return;
    print(s, color, scale);
    print("\n", color, scale);
}
void println(const char *s) {
    println(s, 0x00FFFFFF, 1);
}
void print(const char *s) {
    print(s, 0x00FFFFFF, 1);
}