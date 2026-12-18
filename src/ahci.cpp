// AHCI driver time :O
#include "pci.h"
#include "ahci.h"
#include <stdint.h>
#include <stddef.h>
// find ahci devices :)
uint64_t ahci_find() {
    for (uint32_t b = 0; b < 256; b++)
    for (uint32_t d = 0; d < 32; d++)
    for (uint32_t f = 0; f < 8; f++) {
        if ((pci_read(b, d, f, 0x00) & 0xFFFF) == 0xFFFF) continue;
        uint32_t prd = pci_read(b, d, f, 0x08);
        uint8_t bs =  prd >> 24, sub = prd >> 16, prog = prd >> 8;
        if (bs != 0x01 || sub != 0x06 || prog != 0x01) continue;
        uint32_t ppc = pci_read(b, d, f, 0x04);
        pci_write(b, d, f, 0x04, ppc | 0x06);
        return pci_read(b, d, f, 0x24) & ~0xFu; // BARS (BAR5)
    }
    return 0;
}
extern uint64_t hhdm_offset, kernel_virt_base, kernel_phys_base;
extern "C" void *memset(void*, int, size_t);
extern "C" void *memcpy(void*, const void*, size_t);
static volatile uint32_t *P;
alignas(1024) static uint8_t m[4096];
static uint64_t v2p(void *p) {
    uint64_t v = (uint64_t)p;
    return v >= kernel_virt_base ? v - kernel_virt_base + kernel_phys_base : v - hhdm_offset;
}
bool ahci_init(uint64_t abar) {
    auto h = (volatile uint32_t *)(abar + hhdm_offset);
    h[1] |= 1u << 31;
    for (int i = 0; i < 32; i++) {
        if (!(h[3] >> i & 1)) continue;
        auto p = h + 0x40 + 0x20 * i;
        if ((p[10] & 0xF) != 3 || p[9] != 0x101) continue;
        p[6] &= ~0x11u;
        while (p[6] & 0xC000) {}
        uint64_t b = v2p(m);
        p[0] = b;        p[1] = b >> 32;
        p[2] = b + 1024; p[3] = (b + 1024) >> 32;
        p[12] = -1;
        p[6] |= 0x11;
        P = p;
        return true;
    }
    return false;
}
bool sect(uint64_t lba, void *buf, bool w) {
    auto h = (uint32_t *)m; uint8_t *ct = m + 1280, *d = m + 2048;
    uint64_t c = v2p(ct), dp = v2p(d);
    h[0] = 5 | (w << 6) | (1u << 16);
    h[1] = 0; h[2] = c; h[3] = c >> 32;
    memset(ct, 0, 144);
    auto prd = (uint32_t *)(ct + 128);
    prd[0] = dp; prd[1] = dp >> 32; prd[3] = 511;
    ct[0] = 0x27; ct[1] = 0x80; ct[2] = w ? 0x35 : 0x25;
    ct[7] = 0x40; ct[12] = 1;
    ct[4] = lba; ct[5] = lba >> 8; ct[6] = lba >> 16;
    ct[8] = lba >> 24; ct[9] = lba >> 32; ct[10] = lba >> 40;
    if (w) memcpy(d, buf, 512);
    P[4] = -1;
    asm volatile("" ::: "memory");
    P[14] = 1;
    while (P[14] & 1) if (P[4] & (1u << 30)) return false;
    if (!w) memcpy(buf, d, 512);
    return true;
}
static uint8_t cache[512];
static uint64_t cl = ~0ull;
static bool dirty = false;

bool flush() {
    if (dirty) { if (!sect(cl, cache, true)) return false; dirty = false; }
    return true;
}

static bool load(uint64_t lba) {
    if (cl == lba) return true;
    if (!flush()) return false;
    if (!sect(lba, cache, false)) return false;
    cl = lba;
    return true;
}

bool dread(uint64_t off, void *buf, size_t n) {
    auto b = (uint8_t *)buf;
    while (n) {
        if (!load(off / 512)) return false;
        size_t o = off % 512, c = 512 - o;
        if (c > n) c = n;
        memcpy(b, cache + o, c);
        off += c; b += c; n -= c;
    }
    return true;
}

bool dwrite(uint64_t off, const void *buf, size_t n) {
    auto b = (const uint8_t *)buf;
    while (n) {
        if (!load(off / 512)) return false;
        size_t o = off % 512, c = 512 - o;
        if (c > n) c = n;
        memcpy(cache + o, b, c);
        dirty = true;
        off += c; b += c; n -= c;
    }
    return true;
}