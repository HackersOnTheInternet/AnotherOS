#pragma once
#include <stdint.h>
uint32_t pci_read(uint8_t b, uint8_t d, uint8_t f, uint8_t o);
void pci_write(uint8_t b, uint8_t d, uint8_t f, uint8_t o, uint32_t v);