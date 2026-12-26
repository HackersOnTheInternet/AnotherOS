// testing program btw
#include "prog.h"
#include "../../modstore/modtools/module_api.h"
extern "C" __attribute__((section(".text.entry")))
int entry(Api *k) {
    k->println("yay", 0x00FFFFFF, 1);
    char cmd[] = "ls";
    k->cmd(cmd);
    return 0;
}