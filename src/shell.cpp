// Yay shell >:) !!!!
#include "keyboard.h"
#include "out.h"
#include "display.h"
#include "tools.h"
// Shell command prompt
static char inpd[65535] = "";
char *scp() {
    uint16_t tkp = 0;
    while (true) {
        char ts = wfk();
        if (ts == '\n') {
            inpd[tkp] = 0;
            print("\n", 0x00FFFFFF, 1);
            return inpd;
        }
        if (ts == '\b') {
            if (tkp) {
                Cursor curv = get_cur_val();
                if (curv.x > 20 + 8 * 17) {
                    tkp--;
                    uint64_t nx = curv.x - 8;
                    set_cur(nx, curv.y);
                    print(" ", 0x00FFFFFF, 1);
                    set_cur(nx, curv.y);
                }
            }
            continue;
        }
        if (tkp < sizeof(inpd) - 1) { inpd[tkp++] = ts; char s[2] = { ts, 0 }; print(s, 0x00FFFFFF, 1); }

    }
}
void rc(char *cmd) {
    if (streq(cmd, "test")) {
        print("Success", 0x0000FF00, 1);
        print("\n", 0x00FFFFFF, 1);
    } else {
        if (streq(cmd, "clear")) {
            clear(0x00000000);
            set_cur(20,20);
            return;
        }
        print("Command does not exist", 0x00FF0000, 1);
        print("\n", 0x00FFFFFF, 1);
    }
}
void sksh() {
    clear(0x00000000);
    pinit(20, 20);
    while (true) {
        print("[KERNEL@UNKNOWN] ", 0x00FFFFFF, 1);
        char *cmd = scp();
        if (streq(cmd, "exit")) {
            break;
        }
        rc(cmd);
    }
}