#pragma once
#include <stdint.h>
#include <stddef.h>
uint64_t ahci_find();
bool ahci_init(uint64_t abar);
bool sect(uint64_t lba, void *buf, bool w);
bool flush();
bool dread(uint64_t off, void *buf, size_t n);
bool dwrite(uint64_t off, const void *buf, size_t n);