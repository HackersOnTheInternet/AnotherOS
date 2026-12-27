// testing program btw
#include "prog.h"
#include "module_api.h"
extern "C" __attribute__((section(".text.entry")))
int entry(Api *k) { // Template module
    k->println("yay", 0x00FFFFFF, 1); // Text, 0x??RRGGBB, Scale
    char cmd[] = "ls";
    k->cmd(cmd);
    return 0;
}