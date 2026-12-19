#include "alloc.h"
#include "alloc_test.h"
#include "out.h"
#include <cstdint>

#include "logger.h"
static constexpr size_t TEST_HEAP_SIZE = 64 * 1024;
alignas(16) static uint8_t test_heap[TEST_HEAP_SIZE];
static constexpr size_t MAX_PAYLOAD = TEST_HEAP_SIZE - sizeof(Block);
static bool ok = true;
#define CHECK(cond, msg) do { if (!(cond)) { println("FAIL: " msg, 0x00FF0000, 1); ok = false; return; } } while (0)
static void fill(void *p, size_t n, uint8_t seed) {
    auto *b = static_cast<uint8_t *>(p);
    for (size_t i = 0; i < n; i++) b[i] = static_cast<uint8_t>(seed + i);
}
static bool verify(const void *p, size_t n, uint8_t seed) {
    auto *b = static_cast<const uint8_t *>(p);
    for (size_t i = 0; i < n; i++)
        if (b[i] != static_cast<uint8_t>(seed + i)) return false;
    return true;
}
static void test_basic() {
    log("basic alloc/free", 2);
    heap_init(test_heap, TEST_HEAP_SIZE);
    CHECK(kalloc(0) == nullptr, "kalloc(0) should return null");
    kree(nullptr);
    void *a = kalloc(10);
    void *b = kalloc(100);
    void *c = kalloc(1);
    CHECK(a && b && c, "allocations returned null");
    CHECK(a != b && b != c && a != c, "duplicate pointers");
    CHECK(((uintptr_t)a & 15) == 0, "a not 16-byte aligned");
    CHECK(((uintptr_t)b & 15) == 0, "b not 16-byte aligned");
    CHECK(((uintptr_t)c & 15) == 0, "c not 16-byte aligned");
    fill(a, 10, 1); fill(b, 100, 2); fill(c, 1, 3);
    CHECK(verify(a, 10, 1), "a corrupted");
    CHECK(verify(b, 100, 2), "b corrupted");
    CHECK(verify(c, 1, 3), "c corrupted");
    kree(b); kree(a); kree(c);
}
static void test_coalesce() {
    log("coalescing", 2);
    heap_init(test_heap, TEST_HEAP_SIZE);
    void *p[8];
    for (int i = 0; i < 8; i++) { p[i] = kalloc(1000); CHECK(p[i], "alloc failed"); }
    int order[8] = {3, 1, 5, 0, 7, 2, 6, 4};
    for (int i = 0; i < 8; i++) kree(p[order[i]]);
    void *big = kalloc(MAX_PAYLOAD);
    CHECK(big != nullptr, "heap did not fully coalesce");
    kree(big);
}
static void test_exhaustion() {
    log("exhaustion + recovery", 2);
    heap_init(test_heap, TEST_HEAP_SIZE);
    static void *ptrs[2048];
    int n = 0;
    while (n < 2048 && (ptrs[n] = kalloc(64))) n++;
    CHECK(n > 100 && n < 2048, "unexpected number of allocations");
    CHECK(kalloc(64) == nullptr, "should be out of memory");
    for (int i = 0; i < n; i++) kree(ptrs[i]);
    void *big = kalloc(MAX_PAYLOAD);
    CHECK(big != nullptr, "heap not recovered after freeing everything");
    kree(big);
}
static void test_calloc_realloc() {
    log("calloc / realloc", 2);
    heap_init(test_heap, TEST_HEAP_SIZE);
    void *d = kalloc(256);
    CHECK(d, "alloc failed");
    fill(d, 256, 0xAA);
    kree(d);
    auto *z = static_cast<uint8_t *>(kcalloc(16, 16));
    CHECK(z, "kcalloc failed");
    for (int i = 0; i < 256; i++) CHECK(z[i] == 0, "kcalloc memory not zeroed");
    CHECK(kcalloc(SIZE_MAX, 2) == nullptr, "kcalloc overflow not caught");
    kree(z);
    void *r = kalloc(50);
    fill(r, 50, 7);
    r = krealloc(r, 5000);
    CHECK(r, "grow realloc failed");
    CHECK(verify(r, 50, 7), "realloc lost data");
    r = krealloc(r, 10);
    CHECK(r && verify(r, 10, 7), "shrink realloc lost data");
    CHECK(krealloc(r, 0) == nullptr, "realloc(p,0) should free");
    void *n = krealloc(nullptr, 32);
    CHECK(n, "realloc(null) should act like malloc");
    kree(n);
}
static void test_stress() {
    log("random stress", 2);
    heap_init(test_heap, TEST_HEAP_SIZE);
    struct Slot { void *p; size_t n; uint8_t seed; };
    static Slot slots[64] = {};
    uint32_t rng = 12345;
    auto next = [&]() { rng = rng * 1664525u + 1013904223u; return rng >> 8; };
    for (int iter = 0; iter < 20000; iter++) {
        Slot &s = slots[next() % 64];
        if (s.p) {
            CHECK(verify(s.p, s.n, s.seed), "data corrupted during stress");
            kree(s.p);
            s.p = nullptr;
        } else {
            s.n = 1 + next() % 900;
            s.seed = static_cast<uint8_t>(next());
            s.p = kalloc(s.n);
            if (s.p) {
                CHECK(((uintptr_t)s.p & 15) == 0, "misaligned in stress");
                fill(s.p, s.n, s.seed);
            }
        }
    }
    for (auto &s : slots) if (s.p) { CHECK(verify(s.p, s.n, s.seed), "final verify failed"); kree(s.p); s.p = nullptr; }
    void *big = kalloc(MAX_PAYLOAD);
    CHECK(big != nullptr, "heap leaked or fragmented after stress");
    kree(big);
}
bool alloc_selftest() {
    ok = true;
    test_basic();         if (!ok) {log("basic alloc/free", 1); return false;}
    log("basic alloc/free", 0);
    test_coalesce();      if (!ok) {log("coalescing", 1); return false;}
    log("coalescing", 0);
    test_exhaustion();    if (!ok) {log("exhaustion + recovery", 1); return false;}
    log("exhaustion + recovery", 0);
    test_calloc_realloc(); if (!ok) {log("calloc / realloc", 1); return false;}
    log("calloc / realloc", 0);
    test_stress();        if (!ok) {log("random stress", 1); return false;}
    log("random stress", 0);
    log("ALL TESTS PASSED", 0);
    return true;
}