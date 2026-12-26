#include <stdint.h>
#include <stddef.h>
#include <bearssl.h>
#include "tls.h"
#include "net.h"
#include "tools.h"
#include "alloc.h"
#include "logger.h"
#include "trust_anchors.h"

namespace {
br_ssl_client_context sc;
br_x509_minimal_context xc;
br_sslio_context io;
unsigned char iobuf[BR_SSL_BUFSIZE_BIDI];

inline void port_out(uint16_t p, uint8_t v) { asm volatile("outb %0, %1" : : "a"(v), "Nd"(p)); }
inline uint8_t port_in(uint16_t p) { uint8_t v; asm volatile("inb %1, %0" : "=a"(v) : "Nd"(p)); return v; }

// ---- randomness (CPU RDRAND) ----
bool has_rdrand() {
    uint32_t a = 1, b, c = 0, d;
    asm volatile("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d));
    return c & (1u << 30);
}
bool rdrand64(uint64_t *out) {
    for (int i = 0; i < 10; i++) {
        unsigned char ok;
        asm volatile("rdrand %0; setc %1" : "=r"(*out), "=qm"(ok) : : "cc");
        if (ok) return true;
    }
    return false;
}

// ---- date and time (CMOS clock, QEMU uses UTC) ----
uint8_t cmos(uint8_t reg) { port_out(0x70, reg); return port_in(0x71); }

void read_clock(uint32_t *days, uint32_t *secs) {
    const uint8_t regs[6] = {0x00, 0x02, 0x04, 0x07, 0x08, 0x09};
    uint8_t v[6], again[6];
    bool same;
    do {
        while (cmos(0x0A) & 0x80) {}
        for (int i = 0; i < 6; i++) v[i] = cmos(regs[i]);
        while (cmos(0x0A) & 0x80) {}
        for (int i = 0; i < 6; i++) again[i] = cmos(regs[i]);
        same = true;
        for (int i = 0; i < 6; i++) if (v[i] != again[i]) same = false;
    } while (!same);

    uint8_t fmt = cmos(0x0B);
    bool pm = v[2] & 0x80;
    v[2] &= 0x7F;
    if (!(fmt & 0x04))                       // BCD to binary
        for (int i = 0; i < 6; i++) v[i] = (v[i] & 0x0F) + (v[i] >> 4) * 10;
    if (!(fmt & 0x02)) v[2] = (v[2] % 12) + (pm ? 12 : 0);

    uint32_t y = 2000 + v[5], m = v[4], d = v[3];
    if (m <= 2) y--;
    uint32_t era = y / 400, yoe = y - era * 400;
    uint32_t doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
    uint32_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    *days = era * 146097 + doe + 60;         // days since 1 January, year 0
    *secs = v[2] * 3600u + v[1] * 60u + v[0];
}
int low_read(void *, unsigned char *buf, size_t len) {
    int n = tcp_recv(buf, len, 15000);
    return n > 0 ? n : -1;
}
int low_write(void *, const unsigned char *buf, size_t len) {
    return tcp_send(buf, len, 10000) ? int(len) : -1;
}

void log_error() {
    qlog("tls error ");
    char *s = itoa(br_ssl_engine_last_error(&sc.eng), 10);
    if (s) { qlog(s); kree(s); }
    qlog("\n");
}
}

bool tls_open(const char *host) {
    if (!has_rdrand()) { qlog("tls: CPU has no RDRAND\n"); return false; }
    uint64_t seed[4];
    for (auto &word : seed)
        if (!rdrand64(&word)) { qlog("tls: RDRAND failed\n"); return false; }

    br_ssl_client_init_full(&sc, &xc, TAs, TAs_NUM);
    br_ssl_engine_set_buffer(&sc.eng, iobuf, sizeof iobuf, 1);
    br_ssl_engine_inject_entropy(&sc.eng, seed, sizeof seed);

    uint32_t days, secs;
    read_clock(&days, &secs);
    br_x509_minimal_set_time(&xc, days, secs);

    if (!br_ssl_client_reset(&sc, host, 0)) { log_error(); return false; }
    br_sslio_init(&io, &sc.eng, low_read, nullptr, low_write, nullptr);
    return true;
}

bool tls_write(const void *data, size_t len) {
    if (br_sslio_write_all(&io, data, len) < 0 || br_sslio_flush(&io) < 0) {
        log_error();
        return false;
    }
    return true;
}

int tls_read(void *buf, size_t max) {
    int n = br_sslio_read(&io, buf, max);
    if (n >= 0) return n;
    if (br_ssl_engine_last_error(&sc.eng) == BR_ERR_OK) return 0;
    log_error();
    return -1;
}