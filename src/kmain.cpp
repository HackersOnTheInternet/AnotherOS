// Limine Boot Stuff :/
#include "display.h"
#include "logger.h"
#include "shell.h"
#include "out.h"
#include "disk.h"
#include "tools.h"
// Kmain woo!
extern "C" void kmain() {
    if (display_ready()) {
        linit();
        log("INIT", 0);
        log("Disk Test", 2);
        disk_test();
        log("Disk Test", 3);
        log("Shell", 4);
        sleep_seconds(2);
        sksh();
        clear(0x00000000);
        set_cur(20, 20);
        log("Shell exit-ed", 0);
    }
    while (true) {
        asm volatile("hlt");
    }
}