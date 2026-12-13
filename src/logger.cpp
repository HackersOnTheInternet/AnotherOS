// Logging agent
#include "out.h"
// log
void log(const char *s, int t) {
    print("[ ", 0x00FFFFFF, 1);
    if (t == 0) print("OK", 0x0000FF00, 1);

    // TODO: Finish log types ^
    print(" ] ", 0x00FFFFFF, 1);
    print(s, 0x00FFFFFF, 1);
}
// linit
void linit() { pinit(20, 20); }