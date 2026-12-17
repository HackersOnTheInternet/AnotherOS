// FS :)
#pragma once
#include <stdint.h>
// FILE struct
struct Meta {};
struct File {
    Meta meta;
    char name[256];
    uint64_t start;
    uint64_t end;
    uint64_t size;
};
struct Dir {
    Meta meta;
    char name[256];
    uint64_t start;
    uint64_t end;
    uint64_t sizeb;
    uint64_t sizei;
};