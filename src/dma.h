#pragma once
#include <stdint.h>
void     dma_init(uint64_t hhdm_offset, uint64_t kernel_phys_base, uint64_t kernel_virt_base);
bool     dma_ready();
void    *dma_to_virt(uint64_t phys);
uint64_t dma_to_phys(const void *virt);