#include "out.h"
#include "run_sh_script.h"
#include "tools.h"
#include "sessionvars.h"
#include "alloc.h"
#include "fs.h"
#include "stdint.h"
#include "stddef.h"
#include "builtincmds.h"
char *read(const char* file) {
    char *full = (char*)kalloc(4096);
    if (!full) return nullptr;
    if (!abspath(cwd, file, &full)) { kree(full); return nullptr; }
    int64_t size = fs_size(full);
    if (size < 0) { kree(full); println("stat failed", 0x00FF0000, 1); }
    char *data = (char*)kalloc((size_t)size + 1);
    if (!data) { kree(full); return nullptr; }
    uint64_t off = 0;
    while (off < (uint64_t)size) {
        int64_t n = fs_read(full, off, data + off, (size_t)size - off);
        if (n < 0) { println("read failed. unable to run shell script :(", 0x00FF0000, 1); kree(full); kree(data); }
        if (n == 0) { break; }
        off += n;
    }
    data[off] = 0;
    kree(full);
    return data;
}
char **parse(const char* dat) {
    size_t n = 0;
    while (*dat && *dat) {
        if (*dat == '\n') n++;
        dat++;
    }
    char** commands = split(dat, '\n', &n);
    return commands;
}
int run(const char* file) {
    char* dat = read(file);
    char** commands = parse(dat);
    int n = arglen(commands);
    int i = 0;
    while (i < n) {
        run_command(commands[n]);
        i++;
    }
    return 0;
}