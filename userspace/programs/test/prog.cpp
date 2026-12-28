extern "C" void entry() {
    asm volatile("movq $82, %rax");
    for (;;) asm volatile("hlt");
}