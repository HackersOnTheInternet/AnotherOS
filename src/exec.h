// Load file
#pragma once
#include "stdint.h"
typedef int (*Program)(void);
int kexecute(const char* path, char** argv);
void execute(const char* path, uint64_t STACK_SIZE);