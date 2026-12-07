// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The three SDL names that OpenSupaplex's portable files use: utils.c swaps
// bytes, logging.c logs. Only those two files are built with HAVE_SDL2 and
// this folder on their include path. The rest of SDL is replaced by port/.

#pragma once

#include <stdint.h>

#include "esp_log.h"

#define SDL_Swap16(x)   __builtin_bswap16(x)
#define SDL_SwapLE16(x) ((uint16_t)(x))  // the ESP32-P4 is little-endian
#define SDL_Log(...)    ESP_LOGI("game", __VA_ARGS__)
