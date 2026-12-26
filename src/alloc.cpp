#include "alloc.h"
#include "dma.h"
#include <stdint.h>
#include "logger.h"
static Block *head = nullptr;
static constexpr size_t ALIGN = 16;
static constexpr size_t MIN_PAYLOAD = 16;
static size_t align_up(size_t n) { return (n + ALIGN - 1) & ~(ALIGN - 1); }
static void *k_memset(void *p, int v, size_t n) {
    auto *b = static_cast<uint8_t *>(p);
    while (n--) *b++ = static_cast<uint8_t>(v);
    return p;
}
static void *k_memcpy(void *d, const void *s, size_t n) {
    auto *dp = static_cast<uint8_t *>(d);
    auto *sp = static_cast<const uint8_t *>(s);
    while (n--) *dp++ = *sp++;
    return d;
}
void heap_init(void *base, size_t size) {
    uintptr_t start = (reinterpret_cast<uintptr_t>(base) + ALIGN - 1) & ~(uintptr_t)(ALIGN - 1);
    size -= start - reinterpret_cast<uintptr_t>(base);
    if (size < sizeof(Block) + MIN_PAYLOAD) { head = nullptr; return; }
    head = reinterpret_cast<Block *>(start);
    head->size = size - sizeof(Block);
    head->free = true;
    head->next = nullptr;
}
static void split(Block *b, size_t size) {
    if (b->size < size + sizeof(Block) + MIN_PAYLOAD) return;
    auto *rest = reinterpret_cast<Block *>(reinterpret_cast<uint8_t *>(b + 1) + size);
    rest->size = b->size - size - sizeof(Block);
    rest->free = true;
    rest->next = b->next;
    b->size = size;
    b->next = rest;
}
void *kalloc(size_t size) {
    if (size == 0) return nullptr;
    size = align_up(size);
    if (size < MIN_PAYLOAD) size = MIN_PAYLOAD;
    for (Block *b = head; b; b = b->next) {
        if (b->free && b->size >= size) {
            split(b, size);
            b->free = false;
            return b + 1;
        }
    }
    return nullptr;
}
static void coalesce() {
    for (Block *b = head; b && b->next; ) {
        if (b->free && b->next->free) {
            b->size += sizeof(Block) + b->next->size;
            b->next = b->next->next;
        } else {
            b = b->next;
        }
    }
}
void kree(void *ptr) {
    if (!ptr) return;
    Block *b = static_cast<Block *>(ptr) - 1;
    b->free = true;
    coalesce();
}
void *kcalloc(size_t n, size_t size) {
    if (size && n > SIZE_MAX / size) return nullptr;
    size_t total = n * size;
    void *p = kalloc(total);
    if (p) k_memset(p, 0, total);
    return p;
}
void *krealloc(void *ptr, size_t size) {
    if (!ptr) return kalloc(size);
    if (size == 0) { kree(ptr); return nullptr; }

    Block *b = static_cast<Block *>(ptr) - 1;
    if (b->size >= size) return ptr;

    void *n = kalloc(size);
    if (!n) return nullptr;
    k_memcpy(n, ptr, b->size);
    kree(ptr);
    return n;
}
void *operator new(size_t n)            { return kalloc(n); }
void *operator new[](size_t n)          { return kalloc(n); }
void  operator delete(void *p) noexcept { kree(p); }
void  operator delete[](void *p) noexcept { kree(p); }
void  operator delete(void *p, size_t) noexcept   { kree(p); }
void  operator delete[](void *p, size_t) noexcept { kree(p); }