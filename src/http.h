#pragma once
#include <stdint.h>
#include <stddef.h>
constexpr int HTTP_ERR_URL      = -1;   
constexpr int HTTP_ERR_HTTPS    = -2;   
constexpr int HTTP_ERR_DNS      = -3;
constexpr int HTTP_ERR_CONNECT  = -4;
constexpr int HTTP_ERR_SEND     = -5;
constexpr int HTTP_ERR_RECV     = -6;   
constexpr int HTTP_ERR_PROTO    = -7;   
constexpr int HTTP_ERR_MEM      = -8;
constexpr int HTTP_ERR_CALLBACK = -9;   
constexpr int HTTP_ERR_REDIRECT = -10;
constexpr int HTTP_ERR_NET      = -11;  
constexpr int HTTP_ERR_CHUNKED  = -12;  
typedef bool (*HttpDataCb)(const uint8_t *data, size_t len, void *ctx);
int http_get_stream(const char *url, HttpDataCb cb, void *ctx);
int http_get(const char *url, uint8_t **out, size_t *out_len);