#include "alloc.h"
#include "alloc_test.h"
#include "out.h"
#include <cstdint>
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
    println("basic alloc/free", 0x00FFFFFF, 1);
    heap_init(test_heap, TEST_HEAP_SIZE);
    CHECK(kmalloc(0) == nullptr, "kmalloc(0) should return null");
    kfree(nullptr);
    void *a = kmalloc(10);
    void *b = kmalloc(100);
    void *c = kmalloc(1);
    CHECK(a && b && c, "allocations returned null");
    CHECK(a != b && b != c && a != c, "duplicate pointers");
    CHECK(((uintptr_t)a & 15) == 0, "a not 16-byte aligned");
    CHECK(((uintptr_t)b & 15) == 0, "b not 16-byte aligned");
    CHECK(((uintptr_t)c & 15) == 0, "c not 16-byte aligned");
    fill(a, 10, 1); fill(b, 100, 2); fill(c, 1, 3);
    CHECK(verify(a, 10, 1), "a corrupted");
    CHECK(verify(b, 100, 2), "b corrupted");
    CHECK(verify(c, 1, 3), "c corrupted");
    kfree(b); kfree(a); kfree(c);
}
static void test_coalesce() {
    println("coalescing", 0x00FFFFFF, 1);
    heap_init(test_heap, TEST_HEAP_SIZE);
    void *p[8];
    for (int i = 0; i < 8; i++) { p[i] = kmalloc(1000); CHECK(p[i], "alloc failed"); }
    int order[8] = {3, 1, 5, 0, 7, 2, 6, 4};
    for (int i = 0; i < 8; i++) kfree(p[order[i]]);
    void *big = kmalloc(MAX_PAYLOAD);
    CHECK(big != nullptr, "heap did not fully coalesce");
    kfree(big);
}
static void test_exhaustion() {
    println("exhaustion + recovery", 0x00FFFFFF, 1);
    heap_init(test_heap, TEST_HEAP_SIZE);
    static void *ptrs[2048];
    int n = 0;
    while (n < 2048 && (ptrs[n] = kmalloc(64))) n++;
    CHECK(n > 100 && n < 2048, "unexpected number of allocations");
    CHECK(kmalloc(64) == nullptr, "should be out of memory");
    for (int i = 0; i < n; i++) kfree(ptrs[i]);
    void *big = kmalloc(MAX_PAYLOAD);
    CHECK(big != nullptr, "heap not recovered after freeing everything");
    kfree(big);
}
static void test_calloc_realloc() {
    println("calloc / realloc", 0x00FFFFFF, 1);
    heap_init(test_heap, TEST_HEAP_SIZE);
    void *d = kmalloc(256);
    CHECK(d, "alloc failed");
    fill(d, 256, 0xAA);
    kfree(d);
    auto *z = static_cast<uint8_t *>(kcalloc(16, 16));
    CHECK(z, "kcalloc failed");
    for (int i = 0; i < 256; i++) CHECK(z[i] == 0, "kcalloc memory not zeroed");
    CHECK(kcalloc(SIZE_MAX, 2) == nullptr, "kcalloc overflow not caught");
    kfree(z);
    void *r = kmalloc(50);
    fill(r, 50, 7);
    r = krealloc(r, 5000);
    CHECK(r, "grow realloc failed");
    CHECK(verify(r, 50, 7), "realloc lost data");
    r = krealloc(r, 10);
    CHECK(r && verify(r, 10, 7), "shrink realloc lost data");
    CHECK(krealloc(r, 0) == nullptr, "realloc(p,0) should free");
    void *n = krealloc(nullptr, 32);
    CHECK(n, "realloc(null) should act like malloc");
    kfree(n);
}
static void test_stress() {
    println("random stress", 0x00FFFFFF, 1);
    heap_init(test_heap, TEST_HEAP_SIZE);
    struct Slot { void *p; size_t n; uint8_t seed; };
    static Slot slots[64] = {};
    uint32_t rng = 12345;
    auto next = [&]() { rng = rng * 1664525u + 1013904223u; return rng >> 8; };
    for (int iter = 0; iter < 20000; iter++) {
        Slot &s = slots[next() % 64];
        if (s.p) {
            CHECK(verify(s.p, s.n, s.seed), "data corrupted during stress");
            kfree(s.p);
            s.p = nullptr;
        } else {
            s.n = 1 + next() % 900;
            s.seed = static_cast<uint8_t>(next());
            s.p = kmalloc(s.n);
            if (s.p) {
                CHECK(((uintptr_t)s.p & 15) == 0, "misaligned in stress");
                fill(s.p, s.n, s.seed);
            }
        }
    }
    for (auto &s : slots) if (s.p) { CHECK(verify(s.p, s.n, s.seed), "final verify failed"); kfree(s.p); s.p = nullptr; }
    void *big = kmalloc(MAX_PAYLOAD);
    CHECK(big != nullptr, "heap leaked or fragmented after stress");
    kfree(big);
}
bool alloc_selftest() {
    ok = true;
    test_basic();         if (!ok) return false;
    test_coalesce();      if (!ok) return false;
    test_exhaustion();    if (!ok) return false;
    test_calloc_realloc(); if (!ok) return false;
    test_stress();        if (!ok) return false;
    println("ALL TESTS PASSED", 0x0000FF00, 1);
    return true;
}