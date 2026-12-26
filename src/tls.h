#pragma once
#include <stddef.h>
bool tls_open(const char *host);
bool tls_write(const void *data, size_t len);
int  tls_read(void *buf, size_t max);   // >0 bytes, 0 closed cleanly, -1 error