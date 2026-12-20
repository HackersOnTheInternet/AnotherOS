#pragma once
#include "stdint.h"
#include "stddef.h"
struct Api {
    void (*print)(const char *s, uint32_t color, uint8_t scale);
    void (*println)(const char *s, uint32_t color, uint8_t scale);
    void *(*kalloc)(size_t n);
    void (*kree)(void *p);
    char *(*scp)();
    char *(*inp)();
    char (*wfk)();
    int (*cmd)(char *cmd);
};