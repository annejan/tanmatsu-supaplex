// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The badge's keys and a USB mouse, for OpenSupaplex (sp_input.c).

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Takes the waiting input events. The game task calls this through
// handleSystemEvents(), many times a frame.
void sp_input_pump(void);

// Stops reading input, before a screen that reads the BSP's queue itself.
void sp_input_stop(void);

// Where the pointer is, in game pixels, and whether its buttons are down.
void sp_input_pointer(int* x, int* y, uint8_t* left, uint8_t* right);

// Puts the pointer somewhere, in game pixels.
void sp_input_move_pointer(int x, int y);

#ifdef __cplusplus
}
#endif
