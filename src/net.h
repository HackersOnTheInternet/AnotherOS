#pragma once
#include <stdint.h>
#include <stddef.h>
uint64_t uptime_ms();
constexpr uint32_t ip4(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
    return (uint32_t(a) << 24) | (uint32_t(b) << 16) | (uint32_t(c) << 8) | d;
}
struct NetConfig {
    uint32_t ip, mask, gateway, dns;   
};
bool net_init();
bool net_ready();
void net_config(const NetConfig &c);     
NetConfig net_get_config();
void format_ip(uint32_t ip, char out[16]);
void net_poll();
bool dns_resolve(const char *name, uint32_t *ip_out);
bool tcp_connect(uint32_t ip, uint16_t port, uint32_t timeout_ms);
bool tcp_send(const void *data, size_t len, uint32_t timeout_ms);     
int  tcp_recv(void *buf, size_t max, uint32_t timeout_ms);
void tcp_close();