// Yay shell >:) !!!!
#include "alloc.h"
#include "keyboard.h"
#include "out.h"
#include "display.h"
#include "tools.h"
#include "builtincmds.h"
#include "run_sh_script.h"
#include "sessionvars.h"
// Shell command prompt
static char inpd[131070] = "";
char *scp() {
    uint16_t tkp = 0;
    Cursor start = get_cur_val();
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
                if (curv.x > start.x) {
                    tkp--;
                    uint64_t nx = curv.x - 8;
                    set_cur(nx, curv.y);
                    print(" ", 0x00FFFFFF, 1);
                    set_cur(nx, curv.y);
                }
            }
            continue;
        }
        if (ts == KEY_UP || ts == KEY_DOWN || ts == KEY_LEFT || ts == KEY_RIGHT || ts == 0x1B) {
            continue;
        }
        if (tkp < sizeof(inpd) - 1) { inpd[tkp++] = ts; char s[2] = { ts, 0 }; print(s, 0x00FFFFFF, 1); }

    }
}
void rc(char *cmd) {
    if (cmd[0] == '/') { run(cmd); return; }
    int output = run_command(cmd);
    if (output == -1) println("Command does not exist", 0x00FF0000, 1);
    if (output == 1) println("Command did not complete successfully.", 0x00FF0000, 1);
    if (output == 2) println("Input is too long.", 0x00FF0000, 1);
    if (output == 3) println("Input is not a directory.", 0x00FF0000, 1);
}
void sksh() {
    update_leds();
    clear(0x00000000);
    pinit(20, 20);
    while (true) {
        char* prompt = concat_all("[KERNEL@UNKNOWN ", cwd, " ] ");
        print(prompt, 0x00FFFFFF, 1);
        kree(prompt);
        char *cmd = scp();
        if (streq(cmd, "exit")) {
            break;
        }
        rc(cmd);
    }
}