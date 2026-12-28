// Execution :)
#include "exec.h"

#include <bits/range_access.h>

#include "fs.h"
#include "stdint.h"
#include "out.h"
#include "run_sh_script.h"
#include "tools.h"
#include "sessionvars.h"
#include "alloc.h"
#include "builtincmds.h"
#include "stddef.h"
#include "module_api_internal.h"
#include "keyboard.h"
#include "shell.h"
#include "userspace.h"
// Module Apia
static Api api {
    .print = print,
    .println = println,
    .kalloc = kalloc,
    .kree = kree,
    .sleep = sleep_ms,
    .scp = scp,
    .inp = inp,
    .wfk = wfk,
    .cmd = run_cmd,
    .fs_size = fs_size,
    .fs_read = fs_read
};
// read file
char *rfile(const char *file) {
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
int kexecute(const char* path, char** argv) {
    char *dat = rfile(path);
    if (!dat) return -1;
    auto entry = reinterpret_cast<int (*)(Api *, char **)>(dat);
    int ret = entry(&api, argv);
    kree(dat);
    return ret;
}
void execute(const char* path, uint64_t STACK_SIZE) {
    char *dat = rfile(path);
    if (!dat) return;
    uint64_t user_addr = 0x40000;
    uint64_t user_stack = 0x80000;
    make_user(user_stack);
    make_user(user_addr);
    auto *dest = reinterpret_cast<char*>(user_addr);
    size_t size = fs_size(path);
    for (size_t i = 0; i < size; i++) dest[i] = dat[i];
    enter_r3(user_addr, user_stack + STACK_SIZE);
}