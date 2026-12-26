#include "net.h"
#include "e1000.h"
#include "logger.h"
#include "tools.h"
namespace {
constexpr uint16_t ETH_IP = 0x0800, ETH_ARP = 0x0806;
constexpr size_t   MTU = 1500;
constexpr uint16_t TCP_MSS = 1460;
constexpr size_t   RING_SIZE = 32768;       
constexpr uint8_t F_FIN = 0x01, F_SYN = 0x02, F_RST = 0x04, F_PSH = 0x08, F_ACK = 0x10;
NetConfig cfg = { ip4(10, 0, 2, 15), ip4(255, 255, 255, 0), ip4(10, 0, 2, 2), ip4(10, 0, 2, 3) };
uint8_t  my_mac[6];
bool     ready = false;
uint16_t ip_id = 1;
uint16_t next_port = 49152;
uint8_t rx_frame[2048];
uint8_t tx_frame[1536];
uint8_t seg_buf[1500];
inline uint16_t rd16(const uint8_t *p) { return uint16_t((p[0] << 8) | p[1]); }
inline uint32_t rd32(const uint8_t *p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]; }
inline void wr16(uint8_t *p, uint16_t v) { p[0] = v >> 8; p[1] = v & 0xFF; }
inline void wr32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = (v >> 16) & 0xFF; p[2] = (v >> 8) & 0xFF; p[3] = v & 0xFF; }
inline void mcopy(void *d, const void *s, size_t n) {
    auto *dp = static_cast<uint8_t *>(d); auto *sp = static_cast<const uint8_t *>(s);
    for (size_t i = 0; i < n; i++) dp[i] = sp[i];
}
inline void mset(void *d, uint8_t v, size_t n) { auto *dp = static_cast<uint8_t *>(d); for (size_t i = 0; i < n; i++) dp[i] = v; }
inline bool meq(const void *a, const void *b, size_t n) {
    auto *x = static_cast<const uint8_t *>(a); auto *y = static_cast<const uint8_t *>(b);
    for (size_t i = 0; i < n; i++) if (x[i] != y[i]) return false;
    return true;
}
inline void cpu_relax() {
#if defined(__x86_64__) || defined(__i386__)
    asm volatile ("pause");
#endif
}
inline uint32_t umin(uint32_t a, uint32_t b) { return a < b ? a : b; }
inline bool seq_lt(uint32_t a, uint32_t b) { return int32_t(a - b) < 0; }
uint32_t csum_add(uint32_t sum, const uint8_t *d, size_t n) {
    while (n > 1) { sum += (uint32_t(d[0]) << 8) | d[1]; d += 2; n -= 2; }
    if (n) sum += uint32_t(d[0]) << 8;
    return sum;
}
uint16_t csum_fold(uint32_t s) {
    while (s >> 16) s = (s & 0xFFFF) + (s >> 16);
    return uint16_t(~s);
}
uint32_t pseudo_sum(uint32_t src, uint32_t dst, uint8_t proto, size_t len) {
    return (src >> 16) + (src & 0xFFFF) + (dst >> 16) + (dst & 0xFFFF) + proto + uint32_t(len);
}
uint32_t next_hop(uint32_t dst) {
    return ((dst & cfg.mask) == (cfg.ip & cfg.mask)) ? dst : cfg.gateway;
}
uint16_t ephemeral_port() {
    uint16_t p = next_port++;
    if (next_port < 49152) next_port = 49152;
    return p;
}
struct ArpEntry { uint32_t ip; uint8_t mac[6]; bool valid; };
ArpEntry arp_tab[16];
unsigned arp_rr = 0;
void arp_learn(uint32_t ip, const uint8_t *mac) {
    if (ip == 0 || ip == 0xFFFFFFFFu) return;
    for (auto &e : arp_tab) if (e.valid && e.ip == ip) { mcopy(e.mac, mac, 6); return; }
    ArpEntry &e = arp_tab[arp_rr++ % 16];
    e.valid = true; e.ip = ip; mcopy(e.mac, mac, 6);
}
bool arp_lookup(uint32_t ip, uint8_t *mac) {
    for (auto &e : arp_tab) if (e.valid && e.ip == ip) { mcopy(mac, e.mac, 6); return true; }
    return false;
}
bool eth_send(const uint8_t *dst_mac, uint16_t type, size_t payload_len) {
    mcopy(tx_frame, dst_mac, 6);
    mcopy(tx_frame + 6, my_mac, 6);
    wr16(tx_frame + 12, type);
    for (int i = 0; i < 100000; i++) {                 
        if (e1000_send(tx_frame, 14 + payload_len)) return true;
        cpu_relax();
    }
    return false;
}
void arp_send(uint16_t op, const uint8_t *target_mac, uint32_t target_ip, const uint8_t *eth_dst) {
    uint8_t *a = tx_frame + 14;
    wr16(a, 1); wr16(a + 2, ETH_IP); a[4] = 6; a[5] = 4; wr16(a + 6, op);
    mcopy(a + 8, my_mac, 6); wr32(a + 14, cfg.ip);
    mcopy(a + 18, target_mac, 6); wr32(a + 24, target_ip);
    eth_send(eth_dst, ETH_ARP, 28);
}
void arp_request(uint32_t ip) {
    static const uint8_t bcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    static const uint8_t zero[6] = {};
    arp_send(1, zero, ip, bcast);
}
void handle_arp(const uint8_t *f, size_t len) {
    if (len < 14 + 28) return;
    const uint8_t *a = f + 14;
    if (rd16(a) != 1 || rd16(a + 2) != ETH_IP || a[4] != 6 || a[5] != 4) return;
    uint16_t op = rd16(a + 6);
    uint32_t sender_ip = rd32(a + 14), target_ip = rd32(a + 24);
    arp_learn(sender_ip, a + 8);
    if (op == 1 && target_ip == cfg.ip) arp_send(2, a + 8, sender_ip, a + 8);   
}
bool ip_send(uint32_t dst, uint8_t proto, const uint8_t *payload, size_t len) {
    if (len > MTU - 20) return false;
    uint8_t mac[6];
    if (dst == 0xFFFFFFFFu) mset(mac, 0xFF, 6);
    else if (!arp_lookup(next_hop(dst), mac)) { arp_request(next_hop(dst)); return false; }
    uint8_t *ip = tx_frame + 14;
    ip[0] = 0x45; ip[1] = 0;
    wr16(ip + 2, uint16_t(20 + len));
    wr16(ip + 4, ip_id++);
    wr16(ip + 6, 0x4000);                              
    ip[8] = 64; ip[9] = proto;
    wr16(ip + 10, 0);
    wr32(ip + 12, cfg.ip); wr32(ip + 16, dst);
    wr16(ip + 10, csum_fold(csum_add(0, ip, 20)));
    mcopy(ip + 20, payload, len);
    return eth_send(mac, ETH_IP, 20 + len);
}
uint16_t udp_wait_port = 0;
uint16_t dns_expect_id = 0;
bool     udp_ready = false;
uint32_t dns_result = 0;
bool dns_parse_reply(const uint8_t *m, size_t len, uint16_t id, uint32_t *ip);
bool udp_send(uint32_t dst, uint16_t sport, uint16_t dport, const uint8_t *data, size_t len) {
    if (len > MTU - 28) return false;
    uint8_t *u = seg_buf;
    wr16(u, sport); wr16(u + 2, dport); wr16(u + 4, uint16_t(8 + len)); wr16(u + 6, 0);
    mcopy(u + 8, data, len);
    uint16_t c = csum_fold(csum_add(pseudo_sum(cfg.ip, dst, 17, 8 + len), u, 8 + len));
    wr16(u + 6, c ? c : 0xFFFF);
    return ip_send(dst, 17, u, 8 + len);
}
void handle_udp(uint32_t src, const uint8_t *u, size_t len) {
    if (len < 8) return;
    uint16_t sport = rd16(u), dport = rd16(u + 2), ulen = rd16(u + 4);
    if (ulen < 8 || ulen > len) return;
    if (dport != udp_wait_port || udp_ready) return;
    if (src != cfg.dns || sport != 53) return;
    uint32_t ip;
    if (dns_parse_reply(u + 8, ulen - 8, dns_expect_id, &ip)) { dns_result = ip; udp_ready = true; }
}
void handle_icmp(uint32_t src, const uint8_t *p, size_t len) {
    if (len < 8 || p[0] != 8 || len > sizeof seg_buf) return;     
    mcopy(seg_buf, p, len);
    seg_buf[0] = 0; wr16(seg_buf + 2, 0);
    wr16(seg_buf + 2, csum_fold(csum_add(0, seg_buf, len)));
    ip_send(src, 1, seg_buf, len);
}
enum TcpState { T_CLOSED, T_SYN_SENT, T_ESTABLISHED };
struct Conn {
    bool active;
    TcpState state;
    uint32_t remote_ip;
    uint16_t lport, rport;
    uint32_t iss, snd_una, snd_nxt, rcv_nxt;
    uint16_t mss;
    bool fin_rcvd, fin_sent;
};
Conn conn;
uint8_t  ring[RING_SIZE];
size_t   ring_head = 0, ring_count = 0;
uint32_t ooo_seq = 0;
size_t   ooo_len = 0;
bool     ooo_fin = false;
void conn_reset() {
    conn.active = false; conn.state = T_CLOSED; conn.remote_ip = 0;
    conn.lport = conn.rport = 0; conn.iss = conn.snd_una = conn.snd_nxt = conn.rcv_nxt = 0;
    conn.mss = 536; conn.fin_rcvd = conn.fin_sent = false;
    ring_head = ring_count = 0;
    ooo_len = 0; ooo_fin = false;
}
uint16_t tcp_window() {
    size_t f = RING_SIZE - ring_count;
    return f > 65535 ? 65535 : uint16_t(f);
}
void ring_write(const uint8_t *d, size_t n) {
    size_t tail = (ring_head + ring_count) % RING_SIZE;
    for (size_t i = 0; i < n; i++) { ring[tail] = d[i]; tail = (tail + 1) % RING_SIZE; }
    ring_count += n;
}
void ring_write_at(size_t off, const uint8_t *d, size_t n) {
    size_t idx = (ring_head + ring_count + off) % RING_SIZE;
    for (size_t i = 0; i < n; i++) { ring[idx] = d[i]; idx = (idx + 1) % RING_SIZE; }
}
void ooo_store(uint32_t seq, const uint8_t *p, size_t n, bool fin) {
    if (n == 0) return;                                        
    uint32_t off = seq - conn.rcv_nxt, end = seq + uint32_t(n);
    if (ooo_len) {
        uint32_t oend = ooo_seq + uint32_t(ooo_len);
        bool touches = !seq_lt(oend, seq) && !seq_lt(end, ooo_seq);        
        if (!touches) {
            if (!seq_lt(seq, ooo_seq)) return;                              
            ooo_len = 0; ooo_fin = false;                                   
        }
    }
    ring_write_at(off, p, n);
    if (ooo_len) {
        uint32_t oend = ooo_seq + uint32_t(ooo_len);
        uint32_t nstart = seq_lt(seq, ooo_seq) ? seq : ooo_seq;
        uint32_t nend = seq_lt(oend, end) ? end : oend;
        ooo_seq = nstart; ooo_len = nend - nstart;
        if (fin) ooo_fin = true;
    } else {
        ooo_seq = seq; ooo_len = n; ooo_fin = fin;
    }
}
void ooo_absorb() {
    if (!ooo_len || seq_lt(conn.rcv_nxt, ooo_seq)) return;                  
    uint32_t end = ooo_seq + uint32_t(ooo_len);
    if (seq_lt(conn.rcv_nxt, end)) { ring_count += end - conn.rcv_nxt; conn.rcv_nxt = end; }
    if (ooo_fin && conn.rcv_nxt == end && !conn.fin_rcvd) { conn.fin_rcvd = true; conn.rcv_nxt += 1; }
    ooo_len = 0; ooo_fin = false;
}
bool tcp_send_seg(uint8_t flags, uint32_t seq, const uint8_t *data, size_t len, bool mss_opt) {
    size_t hl = mss_opt ? 24 : 20;
    uint8_t *t = seg_buf;
    wr16(t, conn.lport); wr16(t + 2, conn.rport);
    wr32(t + 4, seq); wr32(t + 8, (flags & F_ACK) ? conn.rcv_nxt : 0);
    t[12] = uint8_t((hl / 4) << 4); t[13] = flags;
    wr16(t + 14, tcp_window()); wr16(t + 16, 0); wr16(t + 18, 0);
    if (mss_opt) { t[20] = 2; t[21] = 4; wr16(t + 22, TCP_MSS); }
    if (len) mcopy(t + hl, data, len);
    uint32_t sum = csum_add(pseudo_sum(cfg.ip, conn.remote_ip, 6, hl + len), t, hl + len);
    wr16(t + 16, csum_fold(sum));
    return ip_send(conn.remote_ip, 6, t, hl + len);
}
void tcp_send_ack() { tcp_send_seg(F_ACK, conn.snd_nxt, nullptr, 0, false); }
void tcp_input(uint32_t src, const uint8_t *s, size_t len) {
    if (len < 20 || !conn.active) return;
    if (csum_fold(csum_add(pseudo_sum(src, cfg.ip, 6, len), s, len)) != 0) return;   
    uint16_t sport = rd16(s), dport = rd16(s + 2);
    if (src != conn.remote_ip || sport != conn.rport || dport != conn.lport) return;
    uint32_t seq = rd32(s + 4), ack = rd32(s + 8);
    size_t doff = size_t(s[12] >> 4) * 4;
    uint8_t flags = s[13];
    if (doff < 20 || doff > len) return;
    const uint8_t *payload = s + doff;
    size_t plen = len - doff;
    if (flags & F_RST) { conn.state = T_CLOSED; return; }
    if (conn.state == T_SYN_SENT) {
        if ((flags & (F_SYN | F_ACK)) == (F_SYN | F_ACK) && ack == conn.snd_nxt) {
            conn.rcv_nxt = seq + 1;
            conn.snd_una = ack;
            uint16_t peer_mss = 536;                                   
            for (size_t i = 20; i + 1 < doff; ) {
                uint8_t kind = s[i];
                if (kind == 0) break;
                if (kind == 1) { i++; continue; }
                uint8_t olen = s[i + 1];
                if (olen < 2 || i + olen > doff) break;
                if (kind == 2 && olen == 4) peer_mss = rd16(s + i + 2);
                i += olen;
            }
            conn.mss = peer_mss < TCP_MSS ? peer_mss : TCP_MSS;
            conn.state = T_ESTABLISHED;
            tcp_send_ack();
        }
        return;
    }
    if (conn.state != T_ESTABLISHED) return;
    if (flags & F_ACK) {
        if (!seq_lt(ack, conn.snd_una) && !seq_lt(conn.snd_nxt, ack)) conn.snd_una = ack;
    }
    if (flags & F_SYN) { tcp_send_ack(); return; }                    
    if (plen == 0 && !(flags & F_FIN)) return;
    
    const uint8_t *p = payload;
    size_t n = plen;
    uint32_t sseq = seq;
    bool fin = (flags & F_FIN) != 0;
    int32_t behind = int32_t(conn.rcv_nxt - sseq);
    if (behind > 0) {
        if (size_t(behind) > n) { tcp_send_ack(); return; }            
        p += behind; n -= size_t(behind); sseq = conn.rcv_nxt;
    }
    uint32_t ahead = sseq - conn.rcv_nxt;
    if (ahead != 0) {                                                  
        if (ahead < RING_SIZE && size_t(ahead) + n <= RING_SIZE - ring_count) ooo_store(sseq, p, n, fin);
        tcp_send_ack();                                                
        return;
    }
    size_t space = RING_SIZE - ring_count;
    size_t take = n < space ? n : space;
    ring_write(p, take);
    conn.rcv_nxt += uint32_t(take);
    if (take == n) {
        if (fin && !conn.fin_rcvd) { conn.fin_rcvd = true; conn.rcv_nxt += 1; ooo_len = 0; ooo_fin = false; }
        else ooo_absorb();
    }
    tcp_send_ack();
}
void handle_ip(const uint8_t *f, size_t len) {
    if (len < 14 + 20) return;
    const uint8_t *ip = f + 14;
    if ((ip[0] >> 4) != 4) return;
    size_t ihl = size_t(ip[0] & 0xF) * 4;
    size_t total = rd16(ip + 2);
    if (ihl < 20 || total < ihl || total > len - 14) return;           
    if (csum_fold(csum_add(0, ip, ihl)) != 0) return;
    if (rd16(ip + 6) & 0x3FFF) return;                                 
    uint32_t src = rd32(ip + 12), dst = rd32(ip + 16);
    if (dst != cfg.ip) return;
    if ((src & cfg.mask) == (cfg.ip & cfg.mask)) arp_learn(src, f + 6);
    const uint8_t *payload = ip + ihl;
    size_t plen = total - ihl;
    switch (ip[9]) {
        case 1:  handle_icmp(src, payload, plen); break;
        case 6:  tcp_input(src, payload, plen); break;
        case 17: handle_udp(src, payload, plen); break;
        default: break;
    }
}
void handle_frame(const uint8_t *f, size_t len) {
    if (len < 14) return;
    static const uint8_t bcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    if (!meq(f, my_mac, 6) && !meq(f, bcast, 6)) return;
    uint16_t type = rd16(f + 12);
    if (type == ETH_ARP) handle_arp(f, len);
    else if (type == ETH_IP) handle_ip(f, len);
}
bool arp_resolve(uint32_t ip, uint8_t *mac, uint32_t timeout_ms) {
    if (arp_lookup(ip, mac)) return true;
    uint64_t deadline = uptime_ms() + timeout_ms, next_req = 0;
    while (uptime_ms() < deadline) {
        if (uptime_ms() >= next_req) { arp_request(ip); next_req = uptime_ms() + 500; }
        net_poll();
        if (arp_lookup(ip, mac)) return true;
        cpu_relax();
    }
    return false;
}
bool prepare_route(uint32_t dst) {
    uint8_t m[6];
    return arp_resolve(next_hop(dst), m, 2000);
}
bool parse_ipv4(const char *s, uint32_t *out) {
    uint32_t v = 0;
    for (int part = 0; part < 4; part++) {
        if (*s < '0' || *s > '9') return false;
        uint32_t n = 0;
        while (*s >= '0' && *s <= '9') { n = n * 10 + uint32_t(*s - '0'); if (n > 255) return false; s++; }
        v = (v << 8) | n;
        if (part < 3) { if (*s != '.') return false; s++; }
    }
    if (*s) return false;
    *out = v;
    return true;
}
bool skip_dns_name(const uint8_t *m, size_t len, size_t *pos) {
    for (;;) {
        if (*pos >= len) return false;
        uint8_t b = m[*pos];
        if (b == 0) { (*pos)++; return true; }
        if ((b & 0xC0) == 0xC0) { *pos += 2; return *pos <= len; }
        *pos += 1 + size_t(b);
    }
}
bool dns_parse_reply(const uint8_t *m, size_t len, uint16_t id, uint32_t *ip) {
    if (len < 12 || rd16(m) != id) return false;
    uint16_t flags = rd16(m + 2);
    if (!(flags & 0x8000) || (flags & 0xF) != 0) return false;        
    uint16_t qd = rd16(m + 4), an = rd16(m + 6);
    size_t pos = 12;
    for (uint16_t i = 0; i < qd; i++) {
        if (!skip_dns_name(m, len, &pos)) return false;
        pos += 4;
        if (pos > len) return false;
    }
    for (uint16_t i = 0; i < an; i++) {                                
        if (!skip_dns_name(m, len, &pos)) return false;
        if (pos + 10 > len) return false;
        uint16_t type = rd16(m + pos), cls = rd16(m + pos + 2), rdlen = rd16(m + pos + 8);
        pos += 10;
        if (pos + rdlen > len) return false;
        if (type == 1 && cls == 1 && rdlen == 4) { *ip = rd32(m + pos); return true; }
        pos += rdlen;
    }
    return false;
}
} 
void format_ip(uint32_t ip, char out[16]) {
    size_t o = 0;
    for (int i = 3; i >= 0; i--) {
        uint32_t b = (ip >> (i * 8)) & 0xFF;
        if (b >= 100) out[o++] = char('0' + b / 100);
        if (b >= 10)  out[o++] = char('0' + (b / 10) % 10);
        out[o++] = char('0' + b % 10);
        if (i) out[o++] = '.';
    }
    out[o] = '\0';
}
void net_poll() {
    int n;
    for (int budget = 128; budget > 0 && (n = e1000_receive(rx_frame, sizeof rx_frame)) > 0; budget--)
        handle_frame(rx_frame, size_t(n));
}
bool net_ready() { return ready; }
void net_config(const NetConfig &c) { cfg = c; ready = false; for (auto &e : arp_tab) e.valid = false; }
NetConfig net_get_config() { return cfg; }
bool net_init() {
    if (ready) return true;
    if (!e1000_init()) return false;
    e1000_get_mac(my_mac);
    conn_reset();
    uint8_t m[6];
    if (!arp_resolve(cfg.gateway, m, 3000)) { qlog("net: gateway did not answer ARP\n"); return false; }
    ready = true;
    return true;
}
bool dns_resolve(const char *name, uint32_t *ip_out) {
    if (!name || !*name || !ip_out) return false;
    if (parse_ipv4(name, ip_out)) return true;
    if (!ready && !net_init()) return false;
    if (!prepare_route(cfg.dns)) return false;
    static uint16_t dns_id = 0x4242;
    uint16_t id = dns_id++;
    uint8_t q[300];
    size_t o = 0;
    wr16(q, id); wr16(q + 2, 0x0100);                                  
    wr16(q + 4, 1); wr16(q + 6, 0); wr16(q + 8, 0); wr16(q + 10, 0);
    o = 12;
    const char *p = name;
    while (*p) {                                                       
        const char *e = p;
        while (*e && *e != '.') e++;
        size_t l = size_t(e - p);
        if (l == 0 || l > 63 || o + 1 + l + 5 > sizeof q) return false;
        q[o++] = uint8_t(l);
        for (size_t i = 0; i < l; i++) q[o++] = uint8_t(p[i]);
        p = *e ? e + 1 : e;
    }
    q[o++] = 0;
    wr16(q + o, 1); wr16(q + o + 2, 1); o += 4;                        
    uint16_t port = ephemeral_port();
    udp_wait_port = port; dns_expect_id = id; udp_ready = false;
    for (int attempt = 0; attempt < 3; attempt++) {
        udp_send(cfg.dns, port, 53, q, o);
        uint64_t until = uptime_ms() + 1500;
        while (uptime_ms() < until) {
            net_poll();
            if (udp_ready) { *ip_out = dns_result; udp_ready = false; udp_wait_port = 0; return true; }
            cpu_relax();
        }
    }
    udp_wait_port = 0;
    return false;
}
bool tcp_connect(uint32_t ip, uint16_t port, uint32_t timeout_ms) {
    if (!ready && !net_init()) return false;
    tcp_close();
    conn_reset();
    if (!prepare_route(ip)) return false;
    conn.active = true; conn.state = T_SYN_SENT;
    conn.remote_ip = ip; conn.rport = port; conn.lport = ephemeral_port();
    conn.iss = uint32_t(uptime_ms()) * 2654435761u + uint32_t(conn.lport) * 64013u;
    conn.snd_una = conn.iss; conn.snd_nxt = conn.iss + 1;
    uint64_t deadline = uptime_ms() + timeout_ms;
    uint32_t rto = 500;
    while (uptime_ms() < deadline && conn.state == T_SYN_SENT) {
        tcp_send_seg(F_SYN, conn.iss, nullptr, 0, true);
        uint64_t until = uptime_ms() + rto;
        if (until > deadline) until = deadline;
        while (uptime_ms() < until && conn.state == T_SYN_SENT) { net_poll(); cpu_relax(); }
        rto *= 2;
    }
    if (conn.state != T_ESTABLISHED) { conn_reset(); return false; }
    return true;
}
bool tcp_send(const void *data, size_t len, uint32_t timeout_ms) {
    if (!conn.active || conn.state != T_ESTABLISHED || conn.fin_sent) return false;
    const uint8_t *p = static_cast<const uint8_t *>(data);
    uint64_t deadline = uptime_ms() + timeout_ms;
    while (len) {
        size_t n = len < conn.mss ? len : conn.mss;
        uint32_t seq = conn.snd_nxt, end = seq + uint32_t(n);
        conn.snd_nxt = end;
        uint32_t rto = 500;
        for (;;) {                                                     
            if (uptime_ms() >= deadline) return false;
            tcp_send_seg(F_PSH | F_ACK, seq, p, n, false);
            uint64_t until = uptime_ms() + rto;
            if (until > deadline) until = deadline;
            while (uptime_ms() < until && conn.state == T_ESTABLISHED && seq_lt(conn.snd_una, end)) {
                net_poll(); cpu_relax();
            }
            if (conn.state != T_ESTABLISHED) return false;
            if (!seq_lt(conn.snd_una, end)) break;
            rto = rto < 4000 ? rto * 2 : rto;
        }
        p += n; len -= n;
    }
    return true;
}
int tcp_recv(void *buf, size_t max, uint32_t timeout_ms) {
    if (!conn.active || !buf || max == 0) return -1;
    uint8_t *out = static_cast<uint8_t *>(buf);
    uint64_t deadline = uptime_ms() + timeout_ms;
    for (;;) {
        if (ring_count) {
            size_t n = max < ring_count ? max : ring_count;
            uint16_t before = tcp_window();
            for (size_t i = 0; i < n; i++) { out[i] = ring[ring_head]; ring_head = (ring_head + 1) % RING_SIZE; }
            ring_count -= n;
            if (before < TCP_MSS && tcp_window() >= TCP_MSS && conn.state == T_ESTABLISHED) tcp_send_ack();   
            return int(n);
        }
        if (conn.fin_rcvd) return 0;
        if (conn.state == T_CLOSED) return -1;
        net_poll();
        if (ring_count) continue;
        if (uptime_ms() >= deadline) return -2;
        cpu_relax();
    }
}
void tcp_close() {
    if (!conn.active) return;
    if (conn.state == T_ESTABLISHED && !conn.fin_sent) {
        uint32_t fin_seq = conn.snd_nxt;
        conn.snd_nxt++;
        conn.fin_sent = true;
        for (int attempt = 0; attempt < 3; attempt++) {
            tcp_send_seg(F_FIN | F_ACK, fin_seq, nullptr, 0, false);
            uint64_t until = uptime_ms() + 400;
            while (uptime_ms() < until && conn.state != T_CLOSED && seq_lt(conn.snd_una, conn.snd_nxt)) {
                net_poll(); cpu_relax();
            }
            if (conn.state == T_CLOSED || !seq_lt(conn.snd_una, conn.snd_nxt)) break;
        }
    }
    conn_reset();
}