#include "out.h"
#include "run_sh_script.h"
#include "tools.h"
#include "sessionvars.h"
#include "alloc.h"
#include "fs.h"
#include "stdint.h"
#include "stddef.h"
#include "builtincmds.h"
#include "logger.h"

char *read(const char *file) {
    char *full;
    if (!abspath(cwd, file, &full)) return nullptr;

    int64_t size = fs_size(full);
    if (size < 0) {
        println("stat failed", 0x00FF0000, 1);
        kree(full);
        return nullptr;
    }
    char *data = (char *)kalloc((size_t)size + 1);
    if (!data) { kree(full); return nullptr; }
    uint64_t off = 0;
    while (off < (uint64_t)size) {
        int64_t n = fs_read(full, off, data + off, (size_t)size - off);
        if (n < 0) {
            println("read failed. unable to run shell script :(", 0x00FF0000, 1);
            kree(full);
            kree(data);
            return nullptr;
        }
        if (n == 0) break;
        off += (uint64_t)n;
    }
    data[off] = '\0';
    kree(full);
    return data;
}
char **parse(const char* dat) {
    size_t n = 0;
    char** commands = split(dat, '\n', &n);
    return commands;
}
int kexecute_sh(const char* file) {
    qlog(concat_all(file, "\n"));
    char* dat = read(file);
    qlog(concat_all(dat, "\n"));
    char** commands = parse(dat);
    qlog(concat_all(*commands, "\n"));
    int n = arglen(commands);
    qlog(concat_all(itoa(n), "\n"));
    int i = 0;
    int ret = 0;
    while (i < n) {
        qlog(concat_all(itoa(i), "\n"));
        qlog(concat(commands[i], "\n"));
        ret = run_cmd(commands[i]);
        qlog(concat_all(commands[i], " completed with code ", itoa(ret), "\n"));
        i++;
    }
    return ret;
}