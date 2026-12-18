#pragma once
#include <stddef.h>
// Block :)
struct alignas(16) Block {
    size_t size;
    bool free;
    Block *next;
};
void heap_init(void *base, size_t size);
void *kmalloc(size_t size);
void  kfree(void *ptr);
void *kcalloc(size_t n, size_t size);
void *krealloc(void *ptr, size_t size);
