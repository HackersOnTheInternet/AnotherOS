// builtins.
#include "out.h"
#include "display.h"
#include "builtincmds.h"
#include <array>
#include "tools.h"
#include "fs.h"
#include "sessionvars.h"
#include "shell.h"
struct command {
    const char* name;
    int (*func)(char*[255]);
};
// write commands here
int cmd_test(char** argv) {
    print("Success", 0x0000FF00, 1);
    print("\n", 0x00FFFFFF, 1);
    return 0;
} // argv is an array
int cmd_ls(char** argv) {
    static char full[4096];
    const char *path = argv[1] ? argv[1] : ".";
    if (!abspath(cwd, path, full, sizeof full)) {
        println("ls: path too long", 0x00FFFFFF, 2);
        return 1;
    }
    bool ok = fs_list(full, [](const char *name, uint64_t size, bool isdir) {
        char result[strlen(name) + 2];
        const char *dir2 = isdir ? "/" : "";
        println(concatfixed(result, strlen(name) + 2, name, dir2), 0x00FFFFFF, 1);
    });
    if (!ok) {
        println("ls: no such directory", 0x00FFFFFF, 1);
        return 3;
    }
    return 0;
}
int cmd_cd(char** argv) {
    static char next[4096];
    if (!abspath(cwd, argv[1], next, sizeof next)) return 2;          // too long
    if (!fs_list(next, [](const char *, uint64_t, bool) {})) return 3; // not a directory
    for (int i = 0; ; i++) {
        cwd[i] = next[i];
        if (!next[i]) return 0;
    }
}
int cmd_cat(char** argv) {
    static char full[4096];
    if (!abspath(cwd, argv[1], full, sizeof full)) return 2;

    char buf[129];
    uint64_t off = 0;
    for (;;) {
        int64_t n = fs_read(full, off, buf, 128);
        if (n < 0) { println("read failed", 0x00FF0000, 1); return 1; }
        if (n == 0) break;
        buf[n] = 0;
        println(buf, 0x00FFFFFF, 1);
        off += n;
    }
    return 0;
}
int cmd_touch(char** argv) {
    static char full[4096];
    if (!abspath(cwd, argv[1], full, sizeof full)) return 2;

    fs_create(full);
    return 0;
}
int cmd_mkdir(char** argv) {
    static char full[4096];
    if (!abspath(cwd, argv[1], full, sizeof full)) return 2;

    fs_mkdir(full);
    return 0;
}
int cmd_rm(char** argv) {
    static char full[4096];
    if (!abspath(cwd, argv[1], full, sizeof full)) return 2;

    fs_remove(full);
    return 0;
}
void echo(char* input) {
    print(input, 0x00FFFFFF, 1);
}
int cmd_write(char** argv) {
    static char full[4096];
    if (!abspath(cwd, argv[1], full, sizeof full)) return 2;
    print(">>> ", 0x00FFFFFF, 1);
    char *items = scp();
    fs_write(full, 0, items, strlen(items));
    return 0;
}

int cmd_clear(char** argv) {
    clear(0x00000000);
    set_cur(20,20);
    return 0;
}
int cmd_cls(char** argv) {
    print("Fuck you", 0x00FF0000, 2);
    print("\n", 0x00FFFFFF, 2);
    return 1;
}
int cmd_help(char** argv) {
    println("Help", 0x00FFFFFF, 1);
    println("clear - clears screen", 0x00FFFFFF, 1);
    println("help - shows this", 0x00FFFFFF, 1);
    println("test - testing", 0x00FFFFFF, 1);
    println("ls - list", 0x00FFFFFF, 1);
    return 0;
}
// echo command
int cmd_echo(char** argv) {
    size_t len = arglen(argv);
    len -= 2;
    char buf[1024];
    char* result;
    int i = 1;
    while (i < len) {
        char* arg = argv[i];
        result = concatfixed(buf, 4096, concatfixed(buf, 4096, result, " "), arg);
    }
    char* arg = argv[i++];
    result = concatfixed(buf, 4096, result, arg);
    println(result, 0x00FFFFFF, 1);
}
// define commands here
constexpr std::array<command, 13> cmdmap {{
    {.name = "clear", .func = cmd_clear},
    {.name = "cls", .func = cmd_cls},
    {.name = "cuda", .func = cmd_cls},
{.name = "help", .func = cmd_help},
{.name = "test", .func = cmd_test}, // i did this because yes
    {.name = "ls", .func = cmd_ls},
    {.name = "cd", .func = cmd_cd},
    {.name = "cat", .func = cmd_cat},
    {.name = "touch", .func = cmd_touch},
    {.name = "write", .func = cmd_write},
    {.name = "mkdir", .func = cmd_mkdir},
    {.name = "rm", .func = cmd_rm},
    {.name = "echo", .func = cmd_echo},
}};
int run_command(char* cmd) {
    constexpr size_t max = 255;
    char* output[max];
    if (!cmd) return -2;
    if (strlen(cmd) < 1) return -2;
    split(cmd, ' ', output, max);
    for (const auto&[name, func] : cmdmap) {
        if (streq(name,output[0])) {
            return func(output);
        }
    }
    // make like sbin check here
    return -1;
}
