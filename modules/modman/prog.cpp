#include "prog.h"
#include "module_api.h"
#define URL "https://raw.githubusercontent.com/HackersOnTheInternet/AoS_modules/refs/heads/main/modules.list"
static constexpr uint32_t WHITE = 0x00FFFFFF;
static constexpr uint32_t RED   = 0x00FF0000;
struct Lines {
    char *text;
    char **items;
    size_t count;
};
static bool append(char *dst, size_t cap, size_t &len, const char *src) {
    while (*src) {
        if (len + 1 >= cap) return false;
        dst[len++] = *src++;
    }
    dst[len] = '\0';
    return true;
}
static void free_lines(Api *k, Lines &l) {
    if (l.items) k->kree(l.items);
    if (l.text) k->kree(l.text);
    l.items = nullptr;
    l.text = nullptr;
    l.count = 0;
}
static bool split_lines(Api *k, char *text, size_t len, Lines &out) {
    size_t count = 0;
    for (size_t i = 0; i < len; i++)
        if (text[i] == '\n') count++;
    if (len && text[len - 1] != '\n') count++;
    char **items = static_cast<char **>(k->kalloc((count + 1) * sizeof(char *)));
    if (!items) return false;
    size_t n = 0, start = 0;
    for (size_t i = 0; i < len; i++) {
        if (text[i] != '\n') continue;
        text[i] = '\0';
        if (i > start && text[i - 1] == '\r') text[i - 1] = '\0';
        items[n++] = text + start;
        start = i + 1;
    }
    if (start < len) items[n++] = text + start;
    items[n] = nullptr;
    out.text = text;
    out.items = items;
    out.count = n;
    return true;
}
static char *read_file(Api *k, const char *path, size_t *out_len) {
    int64_t size = k->fs_size(path);
    if (size < 0) return nullptr;
    char *buf = static_cast<char *>(k->kalloc(static_cast<size_t>(size) + 1));
    if (!buf) return nullptr;
    int64_t got = 0;
    while (got < size) {
        int64_t r = k->fs_read(path, got, buf + got, size - got);
        if (r <= 0) break;
        got += r;
    }
    if (got != size) { k->kree(buf); return nullptr; }
    buf[got] = '\0';
    *out_len = static_cast<size_t>(got);
    return buf;
}
static bool streq(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}
static size_t arglen(char** argv) {
    size_t len = 0;
    while (argv[len]) len++;
    return len;
}
extern "C" __attribute__((section(".text.entry")))
int entry(Api *k, char** argv) {
    char mkdir_cmd[] = "mkdir /temp";
    char rm_cmd[]    = "rm /temp/temp1;rm /temp";
    char get_cmd[]   = "get " URL " /temp/temp1";
    char sel_cmd[]   = "sel /temp/temp1 Module Manager\n";
    char clear_cmd[] = "clear";
    const char path[] = "/temp/temp1";
    k->cmd(mkdir_cmd);
    k->println("obtaining modlist...", WHITE, 1);
    if (k->cmd(get_cmd) != 0) return 1;
    size_t len = 0;
    char *text = read_file(k, path, &len);
    if (!text) { k->println("could not read file", RED, 1); return 1; }
    Lines lines{};
    if (!split_lines(k, text, len, lines)) {
        k->kree(text);
        k->println("out of memory", RED, 1);
        return 1;
    }
    const bool direct = arglen(argv) >= 2 && streq(argv[0], "-S");
    int status = -1;
    if (!direct) status = k->cmd(sel_cmd);
    if (direct || (status >= 0 && static_cast<size_t>(status) < lines.count)) {
        k->cmd(clear_cmd);
        const char *name = direct ? argv[1] : lines.items[status];
        const char *base = "get https://raw.githubusercontent.com/HackersOnTheInternet/AoS_modules/refs/heads/main/download/";
        char download[512];
        size_t n = 0;
        if (!append(download, sizeof download, n, base) ||
            !append(download, sizeof download, n, name) ||
            !append(download, sizeof download, n, ".bin /modstore/") ||
            !append(download, sizeof download, n, name)) {
            k->println("command too long", RED, 1);
            return 1;
            }
        char mk[] = "mkdir /modstore";
        k->println("creating modstore...", WHITE, 1);
        k->cmd(mk);
        k->print("downloading ", WHITE, 1);
        k->print(name, WHITE, 1);
        k->println("...", WHITE, 1);
        k->cmd(download);
        char download2[512];
        size_t n2 = 0;
        k->println("downloading and running setup script", WHITE, 1);
        if (!append(download2, sizeof download, n2, base) ||
            !append(download2, sizeof download, n2, name) ||
            !append(download2, sizeof download, n2, "-setup.sh /temp/setup.sh;/temp/setup.sh")) {
            k->println("command too long", RED, 1);
            return 1;
            }
        char rm_cmd2[] = "rm /temp/setup.sh";
        k->cmd(rm_cmd2);
        k->print("successfully installed ", WHITE, 1);
        k->println(name, WHITE, 1);
    }
    k->cmd(rm_cmd);
    free_lines(k, lines);
    return -(status+1);
}