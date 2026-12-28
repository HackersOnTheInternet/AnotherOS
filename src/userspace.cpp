#include "userspace.h"
#include "bit"
#include "stdint.h"
#include "out.h"
// mkseg function >:D!!!!!!!
constexpr gtd_entry_bits mkseg(bool code, unsigned dpl) {
    return {
        .limit_low = 0xFFFF,
        .base_low = 0,
        .accessed = 0,
        .read_write = 1,
        .confirming_expand_down = 0,
        .code = code,
        .code_data_seg = 1,
        .DPL = dpl,
        .present = 1,
        .limit_high = 0xF,
        .available = 0,
        .long_mode = code,
        .big = !code,
        .gran = 1,
        .base_high = 0
    };
}
// Catch layout mistakes at comp time
static_assert(std::bit_cast<uint64_t>(mkseg(true, 3)));
// set gtd (not tss just yet) (also: gtd which is global descriptor table defines permissions (rings) whether you are in long mode or 64 bit mode and much more)
alignas(8) gtd_entry_bits gtd[7] {
    {}, // 0x0 null (so NUL pointer isnt collison magnet xD)
    mkseg(true, 0), // 0x08 for kernel code (decimal : 8)
    mkseg(false, 0), // 0x10 for kernel data (decimal : 16)
    mkseg(false, 3), // 0x18 for user data (decimal : 24)
    mkseg(true, 3), // 0x20 for user code (decimal : 32)
};
// OHH YEAAHH ITS TSS TIMEEEEEE! (note: tss simply describes what stack to use when an interrupt from ring 3 arrives.)
tss64 tss{};
alignas(16) uint8_t ring0_stack[16384]; // 16 KiB stack for kernel ofc :)
void init_tss() {
    // OH YEAHHHHHHHH!!!!!!!!!!!!!!!!
    tss.rsp[0] = reinterpret_cast<uint64_t>(ring0_stack + sizeof(ring0_stack)); // we point at the end of the stack (which is at the bottom ofc)
    tss.iomap_base = sizeof(tss64);
    auto base = reinterpret_cast<uint64_t>(&tss);
    uint64_t lim = sizeof(tss64) - 1;
    uint64_t low = lim
        | ((base & 0xFFFFFF) << 16)
        | (0x89ULL << 40)
        | (((base >> 24) & 0xFF) << 56);
    uint64_t high = base >> 32;
    gtd[5] = std::bit_cast<gtd_entry_bits>(low);
    gtd[6] = std::bit_cast<gtd_entry_bits>(high);
    asm volatile("ltr %w0" : : "r"(uint16_t{0x28}));
}
// Borring init
void gtdtss_linit() {
    gdtr r{sizeof(gtd) - 1, reinterpret_cast<uint64_t>(gtd)};
    asm volatile(
        "lgdt %0\n\t"
        "pushq $0x08\n\t"
        "leaq 1f(%%rip), %%rax\n\t"
        "pushq %%rax\n\t"
        "lretq\n\t"
        "1:\n\t"
        "movw $0x10, %%ax\n\t"
        "movw %%ax, %%ds\n\t"
        "movw %%ax, %%es\n\t"
        "movw %%ax, %%ss\n\t"
        "movw %%ax, %%gs"
        : : "m"(r) : "rax", "memory"
    );
    init_tss();
}
// print hex
static void print_hex(uint64_t v) {
    char s[17];
    for (int i = 15; i >= 0; i--, v >>= 4) s[i] = "0123456789ABCDEF"[v & 15];
    s[16] = '\0';
    println(s, 0x00FFFFFF, 1);
}
// make user
void make_user(uint64_t virt) {
    constexpr uint64_t HHDM = 0xffff800000000000;
    constexpr uint64_t ADDR = 0x000FFFFFFFFFF000;
    uint64_t CR3;
    asm volatile("mov %%cr3, %0" : "=r"(CR3));
    auto *table = reinterpret_cast<uint64_t*>((CR3 & ADDR) + HHDM);
    for (int shift = 39; shift >= 12; shift -= 9) {
        uint64_t &e = table[(virt >> shift) & 0x1FF];
        if (!(e & 1)) { println("Not Mapped", 0x00FF0000, 1); return; }
        e |= 4 | 2;
        e &= ~(1ULL << 63);
        print_hex(e);
        if (shift < 39 && (e & 0x80)) break;
        table = reinterpret_cast<uint64_t*>((e & ADDR) + HHDM);
    }
    asm volatile("invlpg (%0)" : : "r"(virt) : "memory");
}
// ITS TIMEE!!!!!!!!!!!!!!!!!!!!! OHHH YEAHHHHHH JUMPING TO USERSPACE IRETQ MY ASSS XD
[[noreturn]] void enter_r3(uint64_t rip, uint64_t rsp) {
    asm volatile (
        "pushq $0x1B\n\t"
        "pushq %0\n\t"
        "pushq $0x002\n\t" // RFLAGS -> Interrupts disabled for now :/
        "pushq $0x23\n\t"
        "pushq %1\n\t"
        "iretq"
        : : "r"(rsp), "r"(rip) : "memory"
        );
    __builtin_unreachable();
}