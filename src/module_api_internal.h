#pragma once
#include "stdint.h"
#include "stddef.h"
struct Api {
    void (*print)(const char *s, uint32_t color, uint64_t scale);
    void (*println)(const char *s, uint32_t color, uint64_t scale);
    void *(*kalloc)(size_t n);
    void (*kree)(void *p);
    void (*sleep)(uint32_t ms);
    char *(*scp)();
    char *(*inp)(void (*handler)(char *));
    char (*wfk)();
    int (*cmd)(char *cmd);
    int64_t (*fs_size)(const char *path);
    int64_t (*fs_read)(const char *path, uint64_t off, void *buf, uint64_t n);
};