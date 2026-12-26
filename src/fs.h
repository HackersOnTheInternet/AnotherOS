// FS :)
#pragma once
#include <stdint.h>
// FILE struct
static const int NAME_MAX = 1024; // actually 1023 characters, but ignore that (shh)
enum : uint32_t { T_FILE = 1, T_DIR = 2 };
struct Meta { uint32_t type; };

struct File {
    Meta meta;
    char name[NAME_MAX];
    uint64_t start;
    uint64_t end;
    uint64_t size;
};
struct Dir {
    Meta meta;
    char name[NAME_MAX];
    uint64_t start;
    uint64_t end;
    uint64_t sizeb;
    uint64_t sizei;
};
inline bool mount_failed = true;
inline bool tried_mount = false;
bool fs_format(uint64_t disk_bytes);
bool fs_mount();
bool fs_create(const char *path);
bool fs_mkdir(const char *path);
bool fs_write(const char *path, uint64_t off, const void *buf, uint64_t n);
int64_t fs_read(const char *path, uint64_t off, void *buf, uint64_t n);
bool fs_truncate(const char *path);
bool fs_remove(const char *path);
bool fs_list(const char *path, void (*cb)(const char *name, uint64_t size, bool is_dir));
int64_t fs_size(const char *path);