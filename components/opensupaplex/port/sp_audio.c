// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Music and sound effects for OpenSupaplex, in the place of upstream's
// src/sdl_common/audio.c, which uses SDL_mixer. The files are upstream's:
// audio/music-<type>.xm and audio/<effect>-<type>.wav in the game's folder,
// 16 bit PCM at 44100 Hz, mono or stereo.
//
// The mixer runs in the audio task (audio_out.c), on core 1. It plays the
// music with libxmp and one sound effect on top: a new effect stops the one
// that plays, as Mix_HaltChannel() does in upstream's code.

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio_out.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "xmp.h"

// Upstream's headers
#include "audio.h"

static const char TAG[] = "sound";

SoundType sndType = SoundTypeNone;
SoundType musType = SoundTypeInternalStandard;

static const char* const effect_names[SoundEffectCount] = {
    "explosion", "infotron", "push", "fall", "bug", "base", "exit",
};

typedef struct {
    int16_t* samples;   // in PSRAM
    uint32_t frames;
    uint8_t  channels;  // 1 or 2
} effect_t;

static effect_t effects[SoundEffectCount];

// Owned by the mixer while the lock is not held.
static SemaphoreHandle_t lock;
static xmp_context       music;          // NULL: no music loaded
static bool              music_playing;
static const effect_t*   effect;         // the effect that plays, or NULL
static uint32_t          effect_pos;     // in frames
static int               music_volume  = kMaxVolume;
static int               effect_volume = kMaxVolume;
static bool              initialized;

// Room for one block of the music, in internal RAM like the output block.
#define MIX_FRAMES 512
static int16_t music_block[MIX_FRAMES * 2];

static int16_t clip(int32_t v) {
    return (int16_t)(v > 32767 ? 32767 : (v < -32768 ? -32768 : v));
}

static void fill(int16_t* out, int frames) {
    xSemaphoreTake(lock, portMAX_DELAY);
    while (frames > 0) {
        const int n = frames < MIX_FRAMES ? frames : MIX_FRAMES;
        if (music != NULL && music_playing && music_volume > 0) {
            xmp_play_buffer(music, music_block, n * 2 * (int)sizeof(int16_t), 0);
            for (int i = 0; i < n * 2; i++) {
                out[i] = (int16_t)(music_block[i] * music_volume / kMaxVolume);
            }
        } else {
            memset(out, 0, (size_t)n * 2 * sizeof(int16_t));
        }
        if (effect != NULL && effect_volume > 0) {
            const effect_t* e    = effect;
            uint32_t        left = e->frames - effect_pos;
            const int       m    = (uint32_t)n < left ? n : (int)left;
            for (int i = 0; i < m; i++) {
                int32_t l, r;
                if (e->channels == 2) {
                    l = e->samples[2 * (effect_pos + i)];
                    r = e->samples[2 * (effect_pos + i) + 1];
                } else {
                    l = r = e->samples[effect_pos + i];
                }
                out[2 * i]     = clip(out[2 * i] + l * effect_volume / kMaxVolume);
                out[2 * i + 1] = clip(out[2 * i + 1] + r * effect_volume / kMaxVolume);
            }
            effect_pos += m;
            if (effect_pos >= e->frames) {
                effect = NULL;
            }
        }
        out += n * 2;
        frames -= n;
    }
    xSemaphoreGive(lock);
}

// Reads a whole file into PSRAM. NULL when it is not there.
static uint8_t* read_file(const char* path, long* size) {
    FILE* f = fopen(path, "rb");
    if (f == NULL) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    *size = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t* data = *size > 0 ? heap_caps_malloc((size_t)*size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : NULL;
    if (data != NULL && fread(data, 1, (size_t)*size, f) != (size_t)*size) {
        free(data);
        data = NULL;
    }
    fclose(f);
    return data;
}

static uint32_t le32(const uint8_t* p) {
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint16_t le16(const uint8_t* p) {
    return (uint16_t)(p[0] | p[1] << 8);
}

// A WAV file of 16 bit PCM. The samples stay in the file's buffer: moved to
// its start, so that one free() is enough.
static bool load_wav(const char* path, effect_t* out) {
    long     size = 0;
    uint8_t* data = read_file(path, &size);
    if (data == NULL) {
        ESP_LOGW(TAG, "No %s", path);
        return false;
    }
    if (size < 12 || memcmp(data, "RIFF", 4) != 0 || memcmp(data + 8, "WAVE", 4) != 0) {
        ESP_LOGW(TAG, "%s is not a WAV file", path);
        free(data);
        return false;
    }
    uint16_t channels = 0, bits = 0;
    uint32_t rate     = 0;
    for (long pos = 12; pos + 8 <= size;) {
        const uint32_t len = le32(data + pos + 4);
        if (memcmp(data + pos, "fmt ", 4) == 0 && len >= 16 && pos + 8 + 16 <= size) {
            channels = le16(data + pos + 8 + 2);
            rate     = le32(data + pos + 8 + 4);
            bits     = le16(data + pos + 8 + 14);
        } else if (memcmp(data + pos, "data", 4) == 0) {
            if (bits != 16 || (channels != 1 && channels != 2)) {
                ESP_LOGW(TAG, "%s: %u bit, %u channels, not 16 bit mono or stereo", path, bits, channels);
                break;
            }
            if (rate != AUDIO_SAMPLE_RATE) {
                ESP_LOGW(TAG, "%s is %u Hz, played at %u Hz", path, (unsigned)rate, AUDIO_SAMPLE_RATE);
            }
            const uint32_t bytes = (uint32_t)(len <= size - pos - 8 ? len : size - pos - 8);
            memmove(data, data + pos + 8, bytes);
            out->samples  = (int16_t*)data;
            out->channels = (uint8_t)channels;
            out->frames   = bytes / (2u * channels);
            return true;
        }
        pos += 8 + len + (len & 1);
    }
    free(data);
    return false;
}

static const char* suffix_of(SoundType type, bool for_music) {
    switch (type) {
        case SoundTypeRoland:
            return "roland";
        case SoundTypeAdlib:
            return "adlib";
        case SoundTypeSoundBlaster:
            return for_music ? "adlib" : "blaster";
        case SoundTypeInternalSamples:
            return for_music ? "beep" : "sample";
        case SoundTypeInternalStandard:
            return "beep";
        case SoundTypeNone:
        default:
            return NULL;
    }
}

int8_t initializeAudio(void) {
    lock = xSemaphoreCreateMutex();
    if (lock == NULL) {
        return 1;
    }
    esp_err_t res = audio_out_start(fill);
    if (res != ESP_OK) {
        ESP_LOGE(TAG, "No sound: %s", esp_err_to_name(res));
        return 1;
    }
    initialized = true;
    return 0;
}

void destroyAudio(void) {
    if (initialized) {
        audio_out_stop();
    }
}

static void unload(void) {
    xmp_context  old_music = NULL;
    effect_t     old_effects[SoundEffectCount];
    xSemaphoreTake(lock, portMAX_DELAY);
    old_music     = music;
    music         = NULL;
    music_playing = false;
    effect        = NULL;
    memcpy(old_effects, effects, sizeof(effects));
    memset(effects, 0, sizeof(effects));
    xSemaphoreGive(lock);
    if (old_music != NULL) {
        xmp_end_player(old_music);
        xmp_release_module(old_music);
        xmp_free_context(old_music);
    }
    for (int i = 0; i < SoundEffectCount; i++) {
        free(old_effects[i].samples);
    }
}

static xmp_context load_music(SoundType type) {
    const char* suffix = suffix_of(type, true);
    if (suffix == NULL) {
        return NULL;
    }
    char path[64];
    snprintf(path, sizeof(path), "audio/music-%s.xm", suffix);
    long     size = 0;
    uint8_t* data = read_file(path, &size);
    if (data == NULL) {
        ESP_LOGW(TAG, "No %s", path);
        return NULL;
    }
    xmp_context ctx = xmp_create_context();
    int         res = ctx ? xmp_load_module_from_memory(ctx, data, size) : -1;
    // libxmp keeps its own copy of what it needs.
    free(data);
    if (res != 0) {
        ESP_LOGW(TAG, "%s: libxmp error %d", path, res);
        if (ctx) {
            xmp_free_context(ctx);
        }
        return NULL;
    }
    res = xmp_start_player(ctx, AUDIO_SAMPLE_RATE, 0);  // 16 bit signed stereo
    if (res != 0) {
        ESP_LOGW(TAG, "%s: libxmp could not start: %d", path, res);
        xmp_release_module(ctx);
        xmp_free_context(ctx);
        return NULL;
    }
    ESP_LOGI(TAG, "Music: %s", path);
    return ctx;
}

void setSoundType(SoundType musicType, SoundType effectsType) {
    if (!initialized) {
        return;
    }
    unload();
    sndType = effectsType;
    musType = musicType;

    xmp_context new_music = load_music(musicType);
    effect_t    new_effects[SoundEffectCount];
    memset(new_effects, 0, sizeof(new_effects));
    const char* suffix = suffix_of(effectsType, false);
    for (int i = 0; suffix != NULL && i < SoundEffectCount; i++) {
        char path[64];
        snprintf(path, sizeof(path), "audio/%s-%s.wav", effect_names[i], suffix);
        load_wav(path, &new_effects[i]);
    }

    xSemaphoreTake(lock, portMAX_DELAY);
    music = new_music;
    memcpy(effects, new_effects, sizeof(effects));
    xSemaphoreGive(lock);
}

uint8_t getMusicVolume(void) {
    return (uint8_t)music_volume;
}

void setMusicVolume(uint8_t volume) {
    music_volume = volume > kMaxVolume ? kMaxVolume : volume;
}

uint8_t getSoundEffectsVolume(void) {
    return (uint8_t)effect_volume;
}

void setSoundEffectsVolume(uint8_t volume) {
    effect_volume = volume > kMaxVolume ? kMaxVolume : volume;
}

// From the start, as Mix_PlayMusic() does.
void playMusic(void) {
    if (!initialized) {
        return;
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    if (music != NULL) {
        xmp_restart_module(music);
        music_playing = true;
    }
    xSemaphoreGive(lock);
}

void stopMusic(void) {
    if (!initialized) {
        return;
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    music_playing = false;
    xSemaphoreGive(lock);
}

void playSoundEffect(SoundEffect soundEffect) {
    if (!initialized || soundEffect >= SoundEffectCount) {
        return;
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    effect     = effects[soundEffect].samples != NULL ? &effects[soundEffect] : NULL;
    effect_pos = 0;
    xSemaphoreGive(lock);
}
