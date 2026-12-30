// Input codes for the streamer's input drawing (the same layout as MHGUXX-Relink's actions: SDL scancodes,
// KEY_MOUSE + button, ACT_PAD + SDL gamepad button, ACT_PAD_LT / RT).
#pragma once
#define ACT_PAD    0x2000
#define ACT_PAD_LT (ACT_PAD + 0x40)
#define ACT_PAD_RT (ACT_PAD + 0x41)
