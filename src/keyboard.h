#pragma once
#include <cstdint>
char wfk();
char *inp(void (*handler)(char *));
void update_leds();
uint8_t get_key();
#define KEY_UP    ((char)0x11)
#define KEY_DOWN  ((char)0x12)
#define KEY_LEFT  ((char)0x13)
#define KEY_RIGHT ((char)0x14)