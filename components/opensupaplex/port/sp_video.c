// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The game's 320x200 picture on the panel, in the place of upstream's
// src/sdl2/video.c. The game draws 8-bit colour numbers into gScreenPixels
// and sets a palette of 16 colours. render() turns the picture into RGB565
// through a table of 256 colours, and present() hands it to display.c,
// which scales it on the PPA (pixels 1.2 times as tall as wide, as on a 4:3
// monitor: 640x480 on the panel) while the game goes on with the next frame.
//
// The game's "window" is 320x200: the pointer (sp_input.c) counts in game
// pixels, so getMouseStatus() in supaplex.c does not scale it.

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "display.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "sp_input.h"
#include "sp_tanmatsu.h"

// Upstream's headers
#include "system.h"
#include "video.h"

static const char TAG[] = "video";

// In internal RAM: the game draws into it all the time.
static uint8_t screen_pixels[kScreenWidth * kScreenHeight] __attribute__((aligned(4)));
uint8_t*       gScreenPixels = screen_pixels;

// The colours, as RGB565, for each colour number. Only the first 16 are set.
static DRAM_ATTR uint16_t palette565[256];

// Two pictures: the PPA reads one while render() writes the other.
static uint16_t* pictures[2];
static int       current;

static ScalingMode scaling_mode = ScalingModeAspectFit;

#ifndef SUPAPLEX_RELEASE
// Frame split, every 5 seconds: how long the conversion takes, how many
// frames went out.
static int64_t  split_start;
static int64_t  convert_us;
static unsigned split_frames;
#endif

void initializeVideo(uint8_t fastMode) {
    (void)fastMode;
    for (int i = 0; i < 2; i++) {
        pictures[i] = display_alloc_buffer(kScreenWidth, kScreenHeight);
        if (pictures[i] == NULL) {
            sp_tanmatsu_error_text("Not enough memory for the picture.");
            exitWithError("No memory for the picture\n");
        }
    }
    display_set_pixel_aspect(1.2f);
    esp_err_t res = display_init(kScreenWidth, kScreenHeight);
    if (res != ESP_OK) {
        ESP_LOGE(TAG, "display_init: %s", esp_err_to_name(res));
        sp_tanmatsu_error_text("The display could not be set up.");
        exitWithError("display_init failed\n");
    }
}

// Four pixels at a time: the picture is in PSRAM, so the number of accesses
// is the cost (display.md of the port-game skill).
static IRAM_ATTR __attribute__((noinline)) void convert(uint16_t* restrict out) {
    const uint32_t* in = (const uint32_t*)screen_pixels;
    uint32_t*       o  = (uint32_t*)out;
    for (size_t i = 0; i < kScreenWidth * kScreenHeight / 4; i++) {
        const uint32_t p = in[i];
        o[2 * i]         = palette565[p & 0xff] | (uint32_t)palette565[(p >> 8) & 0xff] << 16;
        o[2 * i + 1]     = palette565[(p >> 16) & 0xff] | (uint32_t)palette565[p >> 24] << 16;
    }
}

void render(void) {
    if (pictures[current] == NULL) {
        return;
    }
#ifndef SUPAPLEX_RELEASE
    const int64_t start = esp_timer_get_time();
#endif
    convert(pictures[current]);
#ifndef SUPAPLEX_RELEASE
    convert_us += esp_timer_get_time() - start;
#endif
}

void present(void) {
    if (pictures[current] == NULL) {
        return;
    }
    display_present_async(pictures[current]);
    current ^= 1;
#ifndef SUPAPLEX_RELEASE
    split_frames++;
    const int64_t now = esp_timer_get_time();
    if (split_start == 0) {
        split_start = now;
    } else if (now - split_start >= 5000000) {
        ESP_LOGI(TAG, "%.1f frames/s, conversion %.2f ms a frame", split_frames * 1e6 / (double)(now - split_start),
                 split_frames ? convert_us / 1000.0 / split_frames : 0.0);
        split_start  = now;
        split_frames = 0;
        convert_us   = 0;
    }
#endif
}

void destroyVideo(void) {
    display_present_wait();
}

ScalingMode getScalingMode(void) {
    return scaling_mode;
}

// The panel has one size: the game's scaling options change nothing.
void setScalingMode(ScalingMode mode) {
    scaling_mode = mode;
}

void getWindowSize(int* width, int* height) {
    *width  = kScreenWidth;
    *height = kScreenHeight;
}

void centerMouse(void) {
    sp_input_move_pointer(kScreenWidth / 2, kScreenHeight / 2);
}

void moveMouse(int x, int y) {
    sp_input_move_pointer(x, y);
}

void hideMouse(void) {
}

void getMouseState(int* x, int* y, uint8_t* leftButton, uint8_t* rightButton) {
    sp_input_pointer(x, y, leftButton, rightButton);
}

void toggleFullscreen(void) {
}

void setFullscreenMode(uint8_t fullscreen) {
    (void)fullscreen;
}

uint8_t getFullscreenMode(void) {
    return 1;
}

static uint16_t rgb565(const Color color) {
    return (uint16_t)(((color.r & 0xf8) << 8) | ((color.g & 0xfc) << 3) | (color.b >> 3));
}

void setGlobalPaletteColor(const uint8_t index, const Color color) {
    palette565[index] = rgb565(color);
}

void setColorPalette(const ColorPalette palette) {
    for (int i = 0; i < kNumberOfColors; i++) {
        palette565[i] = rgb565(palette[i]);
    }
}
