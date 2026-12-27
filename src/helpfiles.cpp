#include "fs.h"
#include "tools.h"
#include "alloc.h"
#include "out.h"
#include "helpfiles.h"
static char *help_token(char *&p) {
    while (*p == ' ' || *p == '\t') p++;
    if (!*p) return nullptr;
    char *start = p;
    while (*p && *p != ' ' && *p != '\t') p++;
    if (*p) *p++ = '\0';
    return start;
}static bool help_has_flag(char **argv, const char *flag) {
    for (size_t i = 2; argv[i]; i++)
        if (streq(argv[i], flag)) return true;
    return false;
}
static bool help_line(char *line, char **argv) {
    while (*line == ' ' || *line == '\t') line++;
    if (!*line || *line == '\r') return true;
    if (*line != '[') return false;    char *head = line + 1;
    char *close = head;
    while (*close && *close != ']') close++;
    if (!*close) return false;
    *close = '\0';
    char *text = close + 1;
    while (*text && *text != '"') text++;
    if (!*text) return false;
    text++;
    char *end = nullptr;
    for (char *q = text; *q; q++)
        if (*q == '"') end = q;
    if (!end) return false;
    *end = '\0';    char *color_s = help_token(head);
    char *scale_s = help_token(head);
    int64_t color = 0, scale = 0;
    if (!color_s || !scale_s || !parse_int(color_s, 16, &color) ||
        !parse_int(scale_s, &scale) || scale < 1 || scale > 255) return false;
    bool has_condition = false;
    while (char *flag = help_token(head)) {
        has_condition = true;
        if (streq(flag, "all")) continue;
        bool exclude = flag[0] == '!';
        if (exclude) flag++;
        if (help_has_flag(argv, flag) == exclude) return true;
    }
    if (!has_condition) return false;
    println(text, static_cast<uint32_t>(color), static_cast<uint8_t>(scale));
    return true;
}int cmd_helpf(char **argv) {
    if (!argv[1]) { println("usage: helpf <topic> [flags]", 0x00FF0000, 1); return 2; }    char *path = concat_all("/helpfiles/", argv[1], ".help");
    if (!path) return 1;    int64_t size = fs_size(path);
    char *buf = size >= 0 ? static_cast<char *>(kalloc(size + 1)) : nullptr;
    if (!buf || fs_read(path, 0, buf, size) != size) {
        println("helpf: could not read help file", 0x00FF0000, 1);
        kree(buf);
        kree(path);
        return 1;
    }
    buf[size] = '\0';    for (char *line = buf; *line; ) {
        char *next = line;
        while (*next && *next != '\n') next++;
        if (*next) *next++ = '\0';
        if (!help_line(line, argv)) println("helpf: bad line in file", 0x00FF0000, 1);
        line = next;
    }    kree(buf);
    kree(path);
    return 0;
}