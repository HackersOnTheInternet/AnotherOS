#pragma once
// Block :)
struct alignas(16) Block {
    size_t size;
    bool free;
    Block *next;
};