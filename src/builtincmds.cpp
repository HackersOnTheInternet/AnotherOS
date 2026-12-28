// builtins.
#include "out.h"
#include "display.h"
#include "builtincmds.h"
#include <array>
#include "tools.h"
#include "fs.h"
#include "sessionvars.h"
#include "shell.h"
#include "keyboard.h"
#include "alloc.h"
#include "alloc_test.h"
#include "disk.h"
#include "exec.h"
#include "http.h"
#include "logger.h"
#include "net.h"
#include "sound.h"
#include "run_sh_script.h"
#include "helpfiles.h"
#include "userspace.h"
struct command {
    const char* name;
    int (*func)(char*[255]);
};
// write commands here
// argv is an array
namespace {
struct Save { const char *path; uint64_t off; };

bool save_cb(const uint8_t *data, size_t len, void *ctx) {
    auto *s = static_cast<Save *>(ctx);
    int64_t w = fs_write(s->path, s->off, data, len);          // adjust if fs_write returns bool/int differently
    if (w < 0) return false;
    s->off += len;
    return true;
}
const char *err_text(int code) {
    switch (code) {
        case HTTP_ERR_URL:      return "bad URL";
        case HTTP_ERR_HTTPS:    return "[old?] https:// is not supported (no TLS), use http://";
        case HTTP_ERR_DNS:      return "could not resolve host";
        case HTTP_ERR_CONNECT:  return "could not connect";
        case HTTP_ERR_SEND:     return "send failed";
        case HTTP_ERR_RECV:     return "connection lost or timed out";
        case HTTP_ERR_PROTO:    return "bad response from server";
        case HTTP_ERR_MEM:      return "out of memory";
        case HTTP_ERR_CALLBACK: return "could not write file";
        case HTTP_ERR_REDIRECT: return "bad or too many redirects";
        case HTTP_ERR_NET:      return "network is down";
        case HTTP_ERR_CHUNKED:  return "server used chunked encoding (unsupported)";
        default:                return "unknown error";
    }
}
}

int cmd_get(char **argv) {
    if (!argv[1] || !argv[2]) { println("usage: get <http-url> <file>", 0x00FF0000, 1); return 2; }
    char *path;
    if (!abspath(cwd, argv[2], &path)) return 2;
    fs_create(path);
    fs_truncate(path);
    Save s{path, 0};
    if (!net_init()) {
        qlog("net_init failed");
        kree(path);
        return 1;
    }
    int status = http_get_stream(argv[1], save_cb, &s);
    int ret = 0;
    if (status >= 200 && status <= 299) {
        char *n = itoa((int64_t)s.off, 10);
        //char *msg = concat_all("saved ", n ? n : "?", " bytes\n");
        //if (msg) { println(msg, 0x0000FF00, 1); kree(msg); }
        kree(n);
    } else if (status < 0) {
        println(err_text(status), 0x00FF0000, 1);
        ret = 1;
    } else {
        char *n = itoa(status, 10);
        char *msg = concat_all("server returned HTTP ", n ? n : "?", "\n");
        if (msg) { println(msg, 0x00FF0000, 1); kree(msg); }
        kree(n);
        ret = 1;
    }
    kree(path);
    return ret;
}
int cmd_ls(char** argv) {
    static char *full[4096];
    const char *path = argv[1] ? argv[1] : ".";
    if (!abspath(cwd, path, full)) {
        println("ls: path too long", 0x00FFFFFF, 2);
        kree(full);
        return 1;
    }
    bool ok = fs_list(*full, [](const char *name, uint64_t size, bool isdir) {
        const char *dir2 = isdir ? "/" : "";
        char *r = concat(name, dir2);
        println(r, 0x00FFFFFF, 1);
        kree(r);
    });
    if (!ok) {
        println("ls: no such directory", 0x00FFFFFF, 1);
        kree(full);
        return 3;
    }
    kree(full);
    return 0;
}
int cmd_cd(char **argv) {
    if (!argv[1]) return 2;
    char *next;
    if (!abspath(cwd, argv[1], &next)) return 2;
    if (!fs_list(next, [](const char *, uint64_t, bool) {})) {
        kree(next);
        return 3;
    }
    size_t len = 0;
    while (next[len]) len++;
    if (len + 1 > sizeof(cwd)) {
        kree(next);
        return 2;
    }
    for (size_t i = 0; i <= len; i++) cwd[i] = next[i];
    kree(next);
    return 0;
}
int cmd_run(char **argv) {
    if (!argv[1]) { println("usage: run <file> [args]", 0x00FF0000, 1); return 1; }
    char** run_argv = argv + 2;
    if (kexecute(argv[1], run_argv) == 3) {
        println("Program exit-ed successfully", 0x0000FF00, 1);
    }
    return 0;
}
int cmd_sleep(char **argv) {
    if (!argv[1]) { println("usage: sleep <ms>", 0x00FF0000, 1); return 1; }
    int64_t ms = 0;
    if (!parse_int(argv[1], &ms) || ms < 0 || ms > 0xFFFFFFFF) {
        println("sleep: invalid time", 0x00FF0000, 1);
        return 1;
    }
    sleep_ms(static_cast<uint32_t>(ms));
    return 0;
}
int cmd_cat(char **argv) {
    if (!argv[1]) return 2;

    char *full;
    if (!abspath(cwd, argv[1], &full)) return 2;

    char buf[129];
    uint64_t off = 0;
    for (;;) {
        int64_t n = fs_read(full, off, buf, 128);
        if (n < 0) {
            println("read failed", 0x00FF0000, 1);
            kree(full);
            return 1;
        }
        if (n == 0) break;
        buf[n] = '\0';
        off += (uint64_t)n;
        char *p = buf;
        while (*p) {
            if (*p == '\n') {
                print("\n", 0x00FFFFFF, 1);
                p++;
                continue;
            }
            char *e = p;
            while (*e && *e != '\n') e++;
            char saved = *e;
            *e = '\0';
            print(p, 0x00FFFFFF, 1);
            *e = saved;
            p = e;
        }
    }
    kree(full);
    return 0;
}
int cmd_touch(char** argv) {
    static char *full[4096];
    if (!abspath(cwd, argv[1], full)) return 2;
    fs_create(*full);
    kree(full);
    return 0;
}
int cmd_mkdir(char** argv) {
    static char *full[4096];
    if (!abspath(cwd, argv[1], full)) return 2;
    fs_mkdir(*full);
    kree(full);
    return 0;
}
int cmd_rm(char** argv) {
    static char *full[4096];
    if (!abspath(cwd, argv[1], full)) return 2;
    fs_remove(*full);
    kree(full);
    return 0;
}
int cmd_write(char** argv) {
    static char *full[4096];
    if (!abspath(cwd, argv[1], full)) return 2;
    print(">>> ", 0x00FFFFFF, 1);
    const char *items = scp();
    fs_write(*full, 0, items, strlen(items));
    kree(full);
    return 0;
}
int cmd_clear(char** argv) {
    clear(0x00000000);
    set_cur(20,20);
    return 0;
}
int cmd_select(char **argv) {
    if (!argv[1]) return -3;

    char *full;
    if (!abspath(cwd, argv[1], &full)) return -3;
    uint64_t sel = 0;
    while (true) {
        cmd_clear(argv);
        size_t argc = arglen(argv);
        for (size_t i = 2; i < argc; i++) {
            if (i > 2) print(" ");
            print(argv[i]);
        }
        print("\n");
        println("ESC to leave", 0x00FFFFFF, 1);
        println("UP/DOWN to select", 0x00FFFFFF, 1);
        println("ENTER to confirm", 0x00FFFFFF, 1);
        char buf[129];
        uint64_t off = 0;
        if (sel == 0) {
            print("> ");
        }
        uint64_t nl = 0;
        for (;;) {
            int64_t n = fs_read(full, off, buf, 128);
            if (n < 0) {
                println("read failed", 0x00FF0000, 1);
                kree(full);
                return -1;
            }
            if (n == 0) break;
            buf[n] = '\0';
            off += (uint64_t)n;
            char *p = buf;
            while (*p) {
                if (*p == '\n') {
                    if (sel == nl) {
                        print(" <");
                    }
                    if (sel+5 > nl && (nl > sel-5 || sel < 5)) {
                        print("\n", 0x00FFFFFF, 1);
                    }
                    nl++;
                    if (sel == nl) {
                        print("> ");
                    }
                    p++;
                    continue;
                }
                char *e = p;
                while (*e && *e != '\n') e++;
                char saved = *e;
                *e = '\0';
                if (sel+5 > nl && (nl > sel-5 || sel < 5)) {
                    print(p, 0x00FFFFFF, 1);
                }
                *e = saved;
                p = e;
            }
        }
        if (sel == nl) {
            print(" <");
        }
        char chr = wfk();
        switch (chr) {
            case 0x0A: {
                kree(full);
                cmd_clear(argv);
                return sel;}
            case KEY_UP: if (sel > 0) sel -= 1; else sel = nl; break;
            case KEY_DOWN: if (sel < nl) sel += 1; else sel = 0; break;
            default: break;
        }
        if (chr == '\x1B') {
            break;
        }
    }
    cmd_clear(argv);
    kree(full);
    return -1;

}
int cmd_cls(char** argv) {
    print("Fuck you", 0x00FF0000, 2);
    print("\n", 0x00FFFFFF, 2);
    return 1;
}
void set_full_color(const uint32_t color) {
    for (uint64_t w = 0; w < get_width(); w++) {
        for (uint64_t h = 0; h < get_height(); h++) {
            plot_pixel(w,h, color);
        }
    }
    set_cur(20,20);
}
void rainbow_screen(uint32_t base) {
    for (uint64_t w = 0; w < get_width(); w++) {
        uint32_t color = base;
        if (w % 3 == 0) {
            base++;
        }
        for (uint64_t h = 0; h < get_height(); h++) {
            plot_pixel(w,h, hue_to_rgb(color));
            if (h % 3 == 0) {
                color++;
            }
        }
    }
    set_cur(20,20);
}
int run_test(uint8_t test, char** argv) {
    cmd_clear(argv);
    switch (test) {
        case 0: println("You running this says this is OK", 0x0000FF00, 1); return 0;
        case 1: {
            println("Running test in 3s (SPACE to speed up)", 0x00FF0000, 1);
            exitable_sleep(3000, 0x20);
            bool code = alloc_selftest();
            alignas(16) static uint8_t heap[1024 * 1024];
            heap_init(heap, sizeof heap);
            print("\n", 0x00FFFFFF, 1);
            return code ? 0 : 1;
        }
        case 2: {
            cmd_clear(argv);
            print("#000000");
            beep(700, 100);
            sleep_ms(900);
            set_full_color(0x00FF0000);
            print("#ff0000");
            beep(700, 100);
            sleep_ms(900);
            set_full_color(0x00FFFF00);
            print("#ffff00");
            beep(700, 100);
            sleep_ms(900);
            set_full_color(0x0000FF00);
            print("#00ff00");
            beep(700, 100);
            sleep_ms(900);
            set_full_color(0x0000FFFF);
            print("#00ffff");
            beep(700, 100);
            sleep_ms(900);
            set_full_color(0x000000FF);
            print("#0000ff");
            beep(700, 100);
            sleep_ms(900);
            set_full_color(0x00FF00FF);
            print("#ff00ff");
            beep(700, 100);
            sleep_ms(900);
            set_full_color(0x00FFFFFF);
            print("#ffffff");
            beep(700, 100);
            sleep_ms(900);
            beep(700, 100);
            for (uint16_t t = 0; t < 256; t++) {
                rainbow_screen(t);
                print("rainbow");
                sleep_ms(10);
            }
            sleep_ms(900);
            beep(700, 100);
            cmd_clear(argv);
            return 0;
        }
        case 3: {
            constexpr uint64_t user_code = 0x400000;
            constexpr uint64_t user_stack = 0x800000;
            auto *code = reinterpret_cast<volatile uint8_t*>(user_code);
            code[0] = 0xEB; // this is jmp $ (i got the machine code instructs from claude)
            code[1] = 0xFE;
            make_user(user_code);
            make_user(user_stack);
            enter_r3(user_code, user_stack + 0x1000);
        }
        default: println("Could not find test", 0x00FF0000, 1); return 1;
    }
}
int cmd_test(char** argv) {
    print("Success", 0x0000FF00, 1);
    print("\n", 0x00FFFFFF, 1);
    uint8_t cy = 0;
    int64_t test;
    if (parse_int(argv[1], &test)) {
        if (test < 3) {
            return run_test(test, argv);
        }
    }
    while (true) {
        cmd_clear(argv);
        println("ESC to leave", 0x00FFFFFF, 1);
        println("UP/DOWN to select", 0x00FFFFFF, 1);
        println("ENTER to confirm", 0x00FFFFFF, 1);
        print("> ", 0x00FFFFFF, 1);
        switch (cy) {
            case 0: print("DEFAULTTEST", 0x00FFFFFF, 1); break;
            case 1: print("MEMALLOCTEST", 0x00FFFFFF, 1); break;
            case 2: print("COLORTEST", 0x00FFFFFF, 1); break;
            case 3: print("USERSPACETEST"); break;
            default: print("ERROR", 0x00FF0000, 1); break;
        }
        println(" <", 0x00FFFFFF, 1);
        print("\n", 0x00FFFFFF, 1);
        println("Description:", 0x00FFFFFF, 1);
        switch (cy) {
            case 0: println("Default keyboard test", 0x00FFFFFF, 1); break;
            case 1: println("ALLOC.cpp test", 0x00FFFFFF, 1); break;
            case 2: println("Tests color", 0x00FFFFFF, 1); break;
            case 3: println("Test userspace (warning: will hang the OS", 0x00FFFFFF, 1); break;
            default: println("ERROR", 0x00FF0000, 1); break;
        }

        char chr = wfk();
        switch (chr) {
            case 0x0A: return run_test(cy, argv);
            case KEY_UP: if (cy > 0) cy -= 1; else cy = 3; break;
            case KEY_DOWN: if (cy < 3) cy += 1; else cy = 0; break;
            default: break;
        }
        if (chr == '\x1B') {
            break;
        }
    }
    cmd_clear(argv);
    return 0;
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
    size_t n = arglen(argv);
    size_t i = 1;
    while (i < n) {
        if (i > 1) print(" ", 0x00FFFFFF, 1);
        print(argv[i], 0x00FFFFFF,1);
        i++;
    }
    print("\n", 0x00FFFFFF, 1);
    return 0;
}
int cmd_capture(char **argv) {
    enable_capture();
    return 0;
}
int cmd_uncapture(char **argv) {
    disable_capture();
    return 0;
}
int cmd_wcapture(char **argv) {
    if (!argv[1]) return 1;
    char *full;
    if (!abspath(cwd, argv[1], &full)) return 2;
    char *items = get_capture();
    if (!items) { kree(full); return 1; }
    fs_create(full);
    fs_write(full, 0, items, strlen(items));
    kree(items);
    kree(full);
    return 0;
}
int cmd_fmnt(char **argv) {
    if (!tried_mount) {
        fs_mount();
    }
    if (mount_failed) {
        print("[y/N: Format disk?] ");
        char* entered_text = scp();
        if (!streq(entered_text, "y")) return 1;
        fs_format(64ull * 1024 * 1024);
        fs_mount();
        if (mount_failed) return 1;
    }
    disk_test();
    return 0;
}
int cmd_urun(char **argv) {
    if (!argv[1]) return 2;
    if (!argv[2]) return 2;
    int64_t buf = 0;
    bool v = parse_int(argv[2], 16, &buf);
    if (!v) { println("Invalid stack size.", 0x00FF0000, 1); return 4; }
    char *p = argv[1];
    execute(p, buf);
    return 0;
}
static bool starts_with(const char *s, const char *prefix) {
    while (*prefix) {
        if (*s++ != *prefix++) return false;
    }
    return true;
} // helper function
// define commands here
constexpr std::array<command, 23> cmdmap {{
    {.name = "clear", .func = cmd_clear},
    {.name = "cls", .func = cmd_cls},
    {.name = "cuda", .func = cmd_cls},
{.name = "help", .func = cmd_help},
{.name = "test2", .func = cmd_test}, // i did this because yes
    {.name = "ls", .func = cmd_ls},
    {.name = "cd", .func = cmd_cd},
    {.name = "cat", .func = cmd_cat},
    {.name = "touch", .func = cmd_touch},
    {.name = "write", .func = cmd_write},
    {.name = "mkdir", .func = cmd_mkdir},
    {.name = "rm", .func = cmd_rm},
    {.name = "echo", .func = cmd_echo},
    {.name = "capture", .func = cmd_capture},
    {.name = "uncapture", .func = cmd_uncapture},
    {.name = "wcapture", .func = cmd_wcapture},
    {.name = "run", .func = cmd_run},
    {.name = "setupdisk", .func = cmd_fmnt},
    {.name = "get", .func = cmd_get},
    {.name = "sel", .func = cmd_select},
    {.name = "sleep", .func = cmd_sleep},
    {.name = "helpf", .func = cmd_helpf},
    {.name = "urun", .func = cmd_urun},
}};
int run_command(char *cmd) {
    if (!cmd || !*cmd) return -2;
    size_t n;
    char **argv = split(cmd, ' ', &n);
    if (!argv) return -3; // out of memory
    if (n == 0) { kree(argv); return -2; }
    int result = -1;
    bool found = false;

    for (const auto &[name, func] : cmdmap) {
        if (streq(name, argv[0])) {
            result = func(argv);
            found = true;
            break;
        }
    }
    if (!found) {
        if (starts_with(argv[0], "/") || starts_with(argv[0], "./")) {
            char *path;
            if (abspath(cwd, argv[0], &path)) {
                result = kexecute_sh(path);
                kree(path);
            }
            } else {
                char *c = concat("/modstore/", argv[0]);
                if (c && fs_size(c) >= 0) {
                    size_t argc = arglen(argv);
                    char **args = static_cast<char **>(kalloc((argc + 2) * sizeof(char *)));
                    if (args) {
                        char run[] = "run";
                        args[0] = run;
                        args[1] = c;
                        for (size_t i = 1; i < argc; i++) args[i + 1] = argv[i];
                        args[argc + 1] = nullptr;
                        result = cmd_run(args);
                        kree(args);
                    }
                }
                kree(c);
        }
    }
    kree(argv);
    return result;
}
int run_cmd(char *cmd) {
    size_t n;
    char **cmds = split(cmd, ';', &n);
    size_t l = arglen(cmds);
    size_t b = 0;
    int x = 0;
    while (b < l) {
        x = run_command(cmds[b]);
        if (x != 0) break;
        b++;
    }
    return x;
}