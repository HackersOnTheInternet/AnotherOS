#pragma once
#include <stdint.h>
#include <stddef.h>
bool e1000_init();
bool e1000_link_up();
void e1000_get_mac(uint8_t out[6]);
bool e1000_send(const void *frame, size_t len);
int e1000_receive(void *buf, size_t buf_size);
void format_mac(const uint8_t mac[6], char out[18]);