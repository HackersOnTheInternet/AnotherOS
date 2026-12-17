// PCI!!!!
#include "pci.h"
#include "in.h"
// oo pci addrs :)
static uint32_t pci_addr(uint8_t b, uint8_t d, uint8_t f, uint8_t o) {
    return 0x80000000u | ((uint32_t)b << 16) | ((uint32_t)d << 11)
      | ((uint32_t)f << 8) | (o & 0xFC);
}
uint32_t pci_read(uint8_t b, uint8_t d, uint8_t f, uint8_t o) {
    outl(0xCF8, pci_addr(b, d, f, o));
    return inl(0xCFC);
}
void pci_write(uint8_t b, uint8_t d, uint8_t f, uint8_t o, uint32_t v) {
    outl(0xCF8, pci_addr(b, d, f, o));
    outl(0xCFC, v);
}
