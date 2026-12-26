#include "http.h"
#include "net.h"
#include "alloc.h"
#include "tls.h"
#include <cstdint>

#include "logger.h"

namespace {
constexpr size_t   RX_CAP = 8192;           
constexpr uint32_t IDLE_TIMEOUT_MS = 15000;
constexpr int      MAX_REDIRECTS = 5;
struct Heap {
    uint8_t *p;
    explicit Heap(size_t n) : p(static_cast<uint8_t *>(kalloc(n))) {}
    ~Heap() { if (p) kree(p); }
};
struct ConnGuard { ~ConnGuard() { tcp_close(); } };
 
char lower(char c) { return (c >= 'A' && c <= 'Z') ? char(c + 32) : c; }
bool starts_with_i(const char *s, const char *prefix) {
    while (*prefix) { if (lower(*s) != lower(*prefix)) return false; s++; prefix++; }
    return true;
}
size_t cstr_len(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
struct Url { char host[256]; uint16_t port; char path[1024]; bool tls;};
bool bad_char(char c) { return static_cast<unsigned char>(c) <= ' ' || c == 0x7F; }
int parse_url(const char *url, Url *u) {
    u->tls = false;
    if (starts_with_i(url, "https://")) { u->tls = true; url += 8; }
    else if (starts_with_i(url, "http://")) url += 7;
    size_t h = 0;
    while (*url && *url != ':' && *url != '/') {
        if (h + 1 >= sizeof u->host || bad_char(*url)) return HTTP_ERR_URL;
        u->host[h++] = *url++;
    }
    u->host[h] = '\0';
    if (h == 0) return HTTP_ERR_URL;
    u->port = u->tls ? 443 : 80;
    if (*url == ':') {
        url++;
        uint32_t p = 0; int digits = 0;
        while (*url >= '0' && *url <= '9') { p = p * 10 + uint32_t(*url - '0'); if (p > 65535) return HTTP_ERR_URL; digits++; url++; }
        if (!digits || p == 0) return HTTP_ERR_URL;
        u->port = uint16_t(p);
    }
    size_t i = 0;
    if (*url == '\0') { u->path[i++] = '/'; }
    else if (*url != '/') return HTTP_ERR_URL;
    while (*url) {
        if (i + 1 >= sizeof u->path || bad_char(*url)) return HTTP_ERR_URL;
        u->path[i++] = *url++;
    }
    u->path[i] = '\0';
    return 0;
}
struct Out {
    char *buf; size_t cap, len; bool ok;
    void add(const char *s) { while (*s) { if (len + 1 >= cap) { ok = false; return; } buf[len++] = *s++; } }
    void num(uint32_t v) { char t[11]; int n = 0; do { t[n++] = char('0' + v % 10); v /= 10; } while (v); while (n) add1(t[--n]); }
    void add1(char c) { if (len + 1 >= cap) { ok = false; return; } buf[len++] = c; }
};
const char *find_header(const char *hdrs, const char *name) {
    const char *p = hdrs;
    while (*p && *p != '\n') p++;
    while (*p) {
        p++;
        const char *n = name, *q = p;
        while (*n && lower(*q) == lower(*n)) { q++; n++; }
        if (!*n && *q == ':') {
            q++;
            while (*q == ' ' || *q == '\t') q++;
            return q;
        }
        while (*p && *p != '\n') p++;
    }
    return nullptr;
}
bool value_has(const char *v, const char *word) {
    for (; *v && *v != '\r' && *v != '\n'; v++) {
        const char *a = v, *b = word;
        while (*b && *a && *a != '\r' && lower(*a) == lower(*b)) { a++; b++; }
        if (!*b) return true;
    }
    return false;
}
bool conn_send(const Url &u, const char *d, size_t n) {
    return u.tls ? tls_write(d, n) : tcp_send(d, n, 5000);
}
int conn_recv(const Url &u, uint8_t *d, size_t n) {
    return u.tls ? tls_read(d, n) : tcp_recv(d, n, IDLE_TIMEOUT_MS);
}
int http_once(const Url &u, HttpDataCb cb, void *ctx, char *loc, size_t loc_cap) {
    uint32_t ip;
    if (!dns_resolve(u.host, &ip)) return HTTP_ERR_DNS;
    if (!tcp_connect(ip, u.port, 10000)) return HTTP_ERR_CONNECT;
    ConnGuard guard;
    if (u.tls && !tls_open(u.host)) return HTTP_ERR_CONNECT;
    char req[1700];
    Out o{req, sizeof req, 0, true};
    o.add("GET "); o.add(u.path); o.add(" HTTP/1.0\r\nHost: "); o.add(u.host);
    if (u.port != (u.tls ? 443 : 80)) { o.add1(':'); o.num(u.port); }
    o.add("\r\nUser-Agent: kernel-http/1.0\r\nAccept: */*\r\nConnection: close\r\n\r\n");
    if (!o.ok) return HTTP_ERR_URL;
    if (!conn_send(u, req, o.len)) return HTTP_ERR_SEND;
    Heap rx(RX_CAP);
    if (!rx.p) return HTTP_ERR_MEM;
    uint8_t *buf = rx.p;

    size_t used = 0, hdr_end = 0;
    bool have_end = false;
    while (!have_end) {
        if (used >= RX_CAP - 1) return HTTP_ERR_PROTO;
        int n = conn_recv(u, buf + used, RX_CAP - 1 - used);
        if (n == 0) return HTTP_ERR_PROTO;
        if (n < 0) return HTTP_ERR_RECV;
        size_t from = used >= 3 ? used - 3 : 0;
        used += size_t(n);
        for (size_t i = from; i + 3 < used; i++) {
            if (buf[i] == '\r' && buf[i + 1] == '\n' && buf[i + 2] == '\r' && buf[i + 3] == '\n') { hdr_end = i; have_end = true; break; }
        }
    }
    size_t body_start = hdr_end + 4;
    buf[hdr_end] = '\0';
    const char *hdrs = reinterpret_cast<const char *>(buf);
    if (!starts_with_i(hdrs, "HTTP/1.") || hdrs[8] != ' ') return HTTP_ERR_PROTO;
    int status = 0;
    for (int i = 9; i < 12; i++) {
        if (hdrs[i] < '0' || hdrs[i] > '9') return HTTP_ERR_PROTO;
        status = status * 10 + (hdrs[i] - '0');
    }
    if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
        const char *l = find_header(hdrs, "location");
        if (!l) return status;
        size_t n = 0;
        while (l[n] && l[n] != '\r' && l[n] != '\n') { if (n + 1 >= loc_cap) return HTTP_ERR_REDIRECT; loc[n] = l[n]; n++; }
        loc[n] = '\0';
        return status;
    }
    if (status < 200 || status > 299) return status;
    const char *te = find_header(hdrs, "transfer-encoding");
    if (te && value_has(te, "chunked")) return HTTP_ERR_CHUNKED;
    uint64_t expected = 0; bool known = false;
    if (const char *cl = find_header(hdrs, "content-length")) {
        uint64_t v = 0; int digits = 0;
        while (*cl >= '0' && *cl <= '9' && v < (1ull << 60)) { v = v * 10 + uint64_t(*cl - '0'); cl++; digits++; }
        if (digits) { expected = v; known = true; }
    }

    uint64_t got = 0;
    size_t first = used - body_start;
    if (known && first > expected) first = size_t(expected);
    if (first) {
        if (!cb(buf + body_start, first, ctx)) return HTTP_ERR_CALLBACK;
        got += first;
    }
    while (!known || got < expected) {
        size_t want = RX_CAP;
        if (known && expected - got < want) want = size_t(expected - got);
        int n = conn_recv(u, buf, want);
        if (n == 0) break;                                      
        if (n < 0) return HTTP_ERR_RECV;
        if (!cb(buf, size_t(n), ctx)) return HTTP_ERR_CALLBACK;
        got += uint64_t(n);
    }
    if (known && got < expected) return HTTP_ERR_RECV;          
    return status;
}
} 
int http_get_stream(const char *url, HttpDataCb cb, void *ctx) {
    if (!url || !cb) return HTTP_ERR_URL;
    if (!net_ready() && !net_init()) return HTTP_ERR_NET;
    char cur[1300];
    if (cstr_len(url) >= sizeof cur) return HTTP_ERR_URL;
    for (size_t i = 0;; i++) { cur[i] = url[i]; if (!url[i]) break; }
    for (int hop = 0; hop <= MAX_REDIRECTS; hop++) {
        Url u;
        int r = parse_url(cur, &u);
        if (r < 0) return r;
        char loc[1024];
        loc[0] = '\0';
        int status = http_once(u, cb, ctx, loc, sizeof loc);
        bool redirect = status == 301 || status == 302 || status == 303 || status == 307 || status == 308;
        if (redirect) { qlog("redirect to: "); qlog(loc); qlog("\n"); }
        if (!redirect || !loc[0]) return status;
        Out o{cur, sizeof cur, 0, true};
        if (starts_with_i(loc, "http://") || starts_with_i(loc, "https://")) o.add(loc);
        else if (loc[0] == '/') {
            o.add(u.tls ? "https://" : "http://"); o.add(u.host);
            if (u.port != (u.tls ? 443 : 80)) { o.add1(':'); o.num(u.port); }
            o.add(loc);
        } else return HTTP_ERR_REDIRECT;
        if (u.tls && starts_with_i(loc, "http://")) return HTTP_ERR_REDIRECT;
        if (!o.ok) return HTTP_ERR_REDIRECT;
        cur[o.len] = '\0';
    }
    return HTTP_ERR_REDIRECT;
}
namespace {
struct Collect { uint8_t *buf; size_t len, cap; bool oom; };
bool collect_cb(const uint8_t *d, size_t n, void *c) {
    auto *col = static_cast<Collect *>(c);
    size_t need = col->len + n + 1;                             
    if (need > col->cap) {
        size_t cap = col->cap ? col->cap * 2 : 4096;
        while (cap < need) cap *= 2;
        auto *nb = static_cast<uint8_t *>(krealloc(col->buf, cap));
        if (!nb) { col->oom = true; return false; }
        col->buf = nb; col->cap = cap;
    }
    for (size_t i = 0; i < n; i++) col->buf[col->len + i] = d[i];
    col->len += n;
    return true;
}
} 
int http_get(const char *url, uint8_t **out, size_t *out_len) {
    if (out) *out = nullptr;
    if (out_len) *out_len = 0;
    Collect col{nullptr, 0, 0, false};
    int status = http_get_stream(url, collect_cb, &col);
    if (col.oom) status = HTTP_ERR_MEM;
    if (status >= 200 && status <= 299) {
        if (!col.buf) {                                         
            col.buf = static_cast<uint8_t *>(kalloc(1));
            if (!col.buf) return HTTP_ERR_MEM;
        }
        col.buf[col.len] = 0;
        if (out) *out = col.buf; else kree(col.buf);
        if (out_len) *out_len = col.len;
        return status;
    }
    if (col.buf) kree(col.buf);
    return status;
}