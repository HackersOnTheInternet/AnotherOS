#include "fs.h"
#include "ahci.h"
union Node { File f; Dir d; };
struct Super {
    uint64_t magic, total;
    Node root;
};
static const uint64_t MAGIC = 0x3253464C41, DATA = 4096;
static const uint64_t ROOT = 16;
static const int MAX_DEPTH = 64;
static uint64_t total;
static bool get(uint64_t at, Node &n) { return dread(at, &n, sizeof n); }
static bool put(uint64_t at, const Node &n) { return dwrite(at, &n, sizeof n); }
static bool scan(const Dir &dir, uint64_t &want, uint64_t len, bool &moved, int depth) {
    if (dir.start < want + len && want < dir.end) { want = dir.end; moved = true; }
    for (uint64_t i = 0; i < dir.sizei; i++) {
        Node n;
        if (!get(dir.start + i * sizeof n, n)) return false;
        if (n.f.meta.type == T_DIR) {
            if (depth >= MAX_DEPTH || !scan(n.d, want, len, moved, depth + 1)) return false;
        } else if (n.f.start < want + len && want < n.f.end) {
            want = n.f.end; moved = true;
        }
    }
    return true;
}
static uint64_t alloc(uint64_t len) {
    uint64_t want = DATA;
    for (;;) {
        Node root;
        bool moved = false;
        if (!get(ROOT, root) || !scan(root.d, want, len, moved, 0)) return 0;
        if (want > total || len > total - want) return 0;
        if (!moved) return want;
    }
}
static bool reserve(Node &n, uint64_t used, uint64_t need) {
    uint64_t cap = n.f.end - n.f.start;
    if (need <= cap) return true;
    if (need > total) return false;
    uint64_t len = cap * 2 > need ? cap * 2 : need;
    len = (len + 4095) & ~4095ull;
    uint64_t to = alloc(len);
    if (!to) {
        len = (need + 511) & ~511ull;
        if (!(to = alloc(len))) return false;
    }
    static uint8_t tmp[512];
    for (uint64_t o = 0; o < used; o += 512) {
        uint64_t c = used - o < 512 ? used - o : 512;
        if (!dread(n.f.start + o, tmp, c) || !dwrite(to + o, tmp, c)) return false;
    }
    n.f.start = to;
    n.f.end = to + len;
    return true;
}
static bool same(const char *a, const char *b) {
    while (*a && *a == *b) a++, b++;
    return *a == *b;
}
static bool find(const Dir &dir, const char *name, Node &n, uint64_t &at) {
    for (uint64_t i = 0; i < dir.sizei; i++) {
        at = dir.start + i * sizeof n;
        if (!get(at, n)) return false;
        if (same(n.f.name, name)) return true;
    }
    return false;
}
static bool part(const char *&p, char out[256]) {
    int i = 0;
    while (*p && *p != '/') {
        if (i >= 255) return false;
        out[i++] = *p++;
    }
    out[i] = 0;
    while (*p == '/') p++;
    return true;
}
static bool lookup(const char *p, Node &n, uint64_t &at) {
    at = ROOT;
    if (!get(at, n)) return false;
    while (*p == '/') p++;
    while (*p) {
        char name[256];
        if (n.f.meta.type != T_DIR || !part(p, name)) return false;
        Dir dir = n.d;
        if (!find(dir, name, n, at)) return false;
    }
    return true;
}
int64_t fs_size(const char *path) {
    Node n;
    uint64_t at;
    if (!lookup(path, n, at)) return -1;
    return n.f.meta.type == T_FILE ? (int64_t)n.f.size : (int64_t)(n.f.end - n.f.start);
}
static bool add(const char *p, uint32_t type) {
    Node dir, n;
    uint64_t at = ROOT, child;
    char name[256];
    int depth = 0;
    if (!get(at, dir)) return false;
    while (*p == '/') p++;
    for (;;) {
        if (!part(p, name) || !name[0]) return false;
        if (!*p) break;
        if (!find(dir.d, name, n, child) || n.f.meta.type != T_DIR) return false;
        dir = n;
        at = child;
        depth++;
    }
    if (depth >= MAX_DEPTH || find(dir.d, name, n, child)) return false;
    uint64_t used = dir.d.sizeb;
    if (!reserve(dir, used, used + sizeof(Node))) return false;
    uint8_t *raw = (uint8_t *)&n;
    for (uint64_t i = 0; i < sizeof n; i++) raw[i] = 0;
    n.f.meta.type = type;
    for (int i = 0; name[i]; i++) n.f.name[i] = name[i];
    if (!put(dir.d.start + used, n)) return false;
    dir.d.sizeb += sizeof(Node);
    dir.d.sizei++;
    return put(at, dir) && flush();
}
bool fs_create(const char *path) { return add(path, T_FILE); }
bool fs_mkdir(const char *path) { return add(path, T_DIR); }
bool fs_format(uint64_t bytes) {
    if (bytes <= DATA) return false;
    Super s;
    uint8_t *raw = (uint8_t *)&s;
    for (uint64_t i = 0; i < sizeof s; i++) raw[i] = 0;
    s.magic = MAGIC;
    s.total = bytes;
    s.root.d.meta.type = T_DIR;
    total = bytes;
    return dwrite(0, &s, sizeof s) && flush();
}
bool fs_mount() {
    Super s;
    tried_mount = true;
    if (!dread(0, &s, sizeof s) || s.magic != MAGIC) { mount_failed=true; return false;}
    total = s.total;
    mount_failed=false;
    return true;
}
bool fs_write(const char *path, uint64_t off, const void *buf, uint64_t len) {
    Node n;
    uint64_t at;
    if (!lookup(path, n, at) || n.f.meta.type != T_FILE) return false;
    if (off > total || len > total - off) return false;
    uint64_t stop = off + len, size = n.f.size;
    if (!reserve(n, size, stop)) return false;
    uint8_t zero = 0;
    for (uint64_t o = size; o < off; o++)
        if (!dwrite(n.f.start + o, &zero, 1)) return false;
    if (!dwrite(n.f.start + off, buf, len)) return false;
    if (stop > size) n.f.size = stop;
    return put(at, n) && flush();
}
int64_t fs_read(const char *path, uint64_t off, void *buf, uint64_t len) {
    Node n;
    uint64_t at;
    if (!lookup(path, n, at) || n.f.meta.type != T_FILE) return -1;
    if (off >= n.f.size) return 0;
    if (len > n.f.size - off) len = n.f.size - off;
    if (!dread(n.f.start + off, buf, len)) return -1;
    return len;
}
bool fs_truncate(const char *path) {
    Node n;
    uint64_t at;
    if (!lookup(path, n, at) || n.f.meta.type != T_FILE) return false;
    n.f.start = n.f.end = n.f.size = 0;
    return put(at, n) && flush();
}
bool fs_remove(const char *p) {
    Node dir, n;
    uint64_t at = ROOT, child;
    char name[256];
    if (!get(at, dir)) return false;
    while (*p == '/') p++;
    for (;;) {
        if (!part(p, name) || !find(dir.d, name, n, child)) return false;
        if (!*p) break;
        if (n.f.meta.type != T_DIR) return false;
        dir = n;
        at = child;
    }
    if (n.f.meta.type == T_DIR && n.d.sizei) return false;
    Node last;
    if (!get(dir.d.start + (dir.d.sizei - 1) * sizeof(Node), last)) return false;
    if (!put(child, last)) return false;
    dir.d.sizei--;
    dir.d.sizeb -= sizeof(Node);
    return put(at, dir) && flush();
}
bool fs_list(const char *path, void (*cb)(const char *, uint64_t, bool)) {
    Node dir, n;
    uint64_t at;
    if (!lookup(path, dir, at) || dir.f.meta.type != T_DIR) return false;
    for (uint64_t i = 0; i < dir.d.sizei; i++) {
        if (!get(dir.d.start + i * sizeof n, n)) return false;
        bool d = n.f.meta.type == T_DIR;
        cb(n.f.name, d ? 0 : n.f.size, d);
    }
    return true;
}