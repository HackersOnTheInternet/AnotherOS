// Limine Boot Stuff :/
#include "display.h"
#include "limine.h"
#include <stdint.h>
// Kmain woo!
extern "C" void kmain() {
    if (display_ready()) {
        print(20, 20, "[", 0x00FFFFFF, 1);
        print(27, 20, " OK ", 0x0000FF00, 1);
        print(60, 20, "] ", 0x00FFFFFF, 1);
        print(80, 20, "Hello, World!", 0x00FFFFFF, 1);
    }
    while (true) {
        asm volatile("hlt");
    }
}