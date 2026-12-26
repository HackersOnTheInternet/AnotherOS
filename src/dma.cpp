#include "dma.h"
static uint64_t g_hhdm = 0, g_kphys = 0, g_kvirt = 0;
static bool g_ready = false;
void dma_init(uint64_t hhdm_offset, uint64_t kernel_phys_base, uint64_t kernel_virt_base) {
    g_hhdm = hhdm_offset;
    g_kphys = kernel_phys_base;
    g_kvirt = kernel_virt_base;
    g_ready = true;
}
bool dma_ready() { return g_ready; }
void *dma_to_virt(uint64_t phys) {
    return reinterpret_cast<void *>(g_hhdm + phys);
}
uint64_t dma_to_phys(const void *virt) {
    uint64_t a = reinterpret_cast<uint64_t>(virt);
    if (g_kvirt && a >= g_kvirt) return a - g_kvirt + g_kphys;
    return a - g_hhdm;
}