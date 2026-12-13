// Limine Boot Stuff :/
#include "display.h"
#include "logger.h"
#include "shell.h"
#include "out.h"
// Kmain woo!
extern "C" void kmain() {
    if (display_ready()) {
        linit();
        log("Hello, World!", 0);
        sksh();
        clear(0x00000000);
        set_cur(20, 20);
        log("Shell exit-ed", 0);
    }
    while (true) {
        asm volatile("hlt");
    }
}