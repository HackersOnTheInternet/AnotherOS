// Limine Boot Stuff :/
#include "alloc.h"
#include "display.h"
#include "logger.h"
#include "shell.h"
#include "out.h"
#include "disk.h"
#include "tools.h"
#include "alloc_test.h"
#include "sound.h"
#include "userspace.h"
// Kmain woo!
void setup_dma();
extern "C" void kmain() {
    gtdtss_linit();
    if (display_ready()) {
        setup_timer();
        asm volatile("sti");
        for (uint8_t i = 0; i < 8; i++) {
            for (uint8_t j = 0; j < 1; j++) {
                linit();
                log("INIT", 0);
                log("MEMTEST", 2);
                if (!alloc_selftest()) {
                    log("allocator self-test failed", 1);
                    break;
                }
                log("MEMTEST", 0);
                alignas(16) static uint8_t heap[1024 * 1024];
                heap_init(heap, sizeof heap);
                setup_dma();
                beep(1000,50);
                exitable_sleep(950);
                log("Disk Test", 2);
                disk_test();
                log("Disk Test", 0);
                log("Shell in 2 seconds...", 2);
                beep(800,50);
                sleep_ms(50);
                beep(1000,100);
                exitable_sleep(1800);
                sksh();
                clear(0x00000000);
                set_cur(20, 20);
                log("Shell exit-ed", 3);
            }
            beep(100,500);
            if (i != 7) {
                log("Trying to reload...", 2);
                sleep_ms(200);
            }
        }
        log("Could not reload. (Crashloop?)", 1);
    }
    while (true) {
        asm volatile("hlt");
    }
}