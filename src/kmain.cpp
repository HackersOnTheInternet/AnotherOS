// Limine Boot Stuff :/
#include "display.h"
#include "limine.h"
#include <stdint.h>
// Kmain woo!
extern "C" void kmain() {
    if (display_ready()) {
        print(20, 20, "WOW HELLO WORLD", 0x00FFFFFF, 2);
    }
    while (true) {
        asm volatile("hlt");
    }
}