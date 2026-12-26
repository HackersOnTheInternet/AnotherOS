// Load file
#pragma once
typedef int (*Program)(void);
int kexecute(const char* path, char** argv);