// SPDX-FileCopyrightText: 2020 Sergio Padrino
// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Time, events and the way out for OpenSupaplex, in the place of upstream's
// src/sdl_common/system.c. int8handler() and emulateClock() are upstream's,
// unchanged: they stand in for the DOS timer interrupt that counted the
// game's clock and the length of a sound.

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "crashlog.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sp_input.h"
#include "sp_tanmatsu.h"

// Upstream's headers
#include "globals.h"
#include "system.h"

void initializeSystem(void) {
}

void destroySystem(void) {
}

uint8_t isOld3DSSystem(void) {
    return 0;
}

void exitWithError(const char* format, ...) {
    char    text[256];
    va_list argptr;
    va_start(argptr, format);
    vsnprintf(text, sizeof(text), format, argptr);
    va_end(argptr);
    sp_tanmatsu_error_text(text);
    exit(errno ? errno : 1);
}

static void int8handler(void) {
    if (gIsGameRunning != 0) {
        gAuxGameSeconds20msAccumulator++;
        if (gAuxGameSeconds20msAccumulator >= 50) {
            gAuxGameSeconds20msAccumulator = 0;
            gGameSeconds++;
            if (gGameSeconds >= 60) {
                gGameSeconds = 0;
                gGameMinutes++;
                if (gGameMinutes >= 60) {
                    gGameMinutes = 0;
                    gGameHours++;
                }
            }
        }
    }

    if (gCurrentSoundDuration != 0) {
        gCurrentSoundDuration--;
        if (gCurrentSoundDuration == 0) {
            gCurrentSoundPriority = 0;
        }
    }
}

static void emulateClock(void) {
    static uint32_t       sLastTickCount  = 0;
    static uint32_t       sRemainingTicks = 0;
    static const uint32_t sClockInterval  = 20;  // 20 ms is what the original game seemed to use

    if (sLastTickCount == 0) {
        sLastTickCount = getTime();
        return;
    }

    sRemainingTicks += getTime() - sLastTickCount;

    while (sRemainingTicks > sClockInterval) {
        int8handler();
        sRemainingTicks -= sClockInterval;
    }

    sLastTickCount = getTime();
}

// Every loop of the game calls this, also while it waits for a key or is
// paused without drawing: the game is not stuck while it does.
void handleSystemEvents(void) {
    crashlog_progress();
    sp_input_pump();
    emulateClock();
}

uint32_t getTime(void) {
    return (uint32_t)(esp_timer_get_time() / 1000);
}

// The tick is 10 ms: sleep whole ticks, and wait out the rest without
// sleeping (tanmatsu-duke3d: port/sdl12_core.c, SDL_Delay()).
void waitTime(uint32_t time) {
    const int64_t end   = esp_timer_get_time() + (int64_t)time * 1000;
    const uint32_t ticks = time / portTICK_PERIOD_MS;
    if (ticks > 0) {
        vTaskDelay(ticks);
    }
    const int64_t left = end - esp_timer_get_time();
    if (left > 0) {
        esp_rom_delay_us((uint32_t)left);
    }
}
