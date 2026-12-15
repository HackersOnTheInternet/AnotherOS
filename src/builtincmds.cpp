//
// Created by slushy on 2026-12-14.
//

#include "out.h"
#include "display.h"
#include "builtincmds.h"
#include <array>
#include <cstddef>
#include "tools.h"
struct command {
    const char* name;
    int (*func)();
};
template <std::size_t N>
static bool contains(const char* (&arr)[N], const char* target) {
    for (std::size_t i = 0; i < N; ++i) {
        if (arr[i] != nullptr && streq(arr[i], target) == 0) {
            return true;
        }
    }
    return false;
}
bool command_exists(char* cmd) {
    const char* cmds[] = {"clear", "test", "help", "cls"};

    if (contains(cmds, cmd)) {
        return true;
    }

    return false;
}
// write commands here
int cmd_test() {
    print("Success", 0x0000FF00, 1);
    print("\n", 0x00FFFFFF, 1);
    return 0;
}
int cmd_clear() {
    clear(0x00000000);
    set_cur(20,20);
    return 0;
}
int cmd_cls() {
    print("Fuck you", 0x00FF0000, 2);
    print("\n", 0x00FFFFFF, 2);
    return 1;
}
int cmd_help() {
    println("Help\n", 0x00FFFFFF, 1);
    println("clear - clears screen\n", 0x00FFFFFF, 1);
    println("help - shows this\n", 0x00FFFFFF, 1);
    println("test - testing\n", 0x00FFFFFF, 1);
    return 0;
}
// define commands here
constexpr std::array<command, 4> cmdmap {{
    {.name = "clear", .func = cmd_clear},
    {.name = "cls", .func = cmd_cls},
    {.name = "help", .func = cmd_help},
    {.name = "test", .func = cmd_test}
}};
int run_command(char* cmd) {
    for (const auto&[name, func] : cmdmap) {
        if (streq(name,cmd)) {
            return func();
        }
    }
    return -1;
}
