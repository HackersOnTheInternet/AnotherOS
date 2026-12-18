// exec.h
#include "exec.h"
#include "fs.h"
#include "out.h"
#include "sessionvars.h"
#include "tools.h"
#include "stdint.h"
// Kexecute
int kexecute(char* fname, uint64_t fsize) {
    //static uint64_t[fsize];
    //if (!abspath(cwd, fname));
}
//static char full[4096];
//if (!abspath(cwd, argv[1], full, sizeof full)) return 2;
//char buf[129];
//uint64_t off = 0;
//for (;;) {
//    int64_t n = fs_read(full, off, buf, 128);
//    if (n < 0) { println("read failed", 0x00FF0000, 1); return 1; }
//    if (n == 0) break;
//    buf[n] = 0/;
//    println(buf, 0x00FFFFFF, 1);
//    off += n;
//}