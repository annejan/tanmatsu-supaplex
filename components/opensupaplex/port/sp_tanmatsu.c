// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Starts OpenSupaplex on its own task and gives it a way out, and makes the
// game's relative paths work. After tanmatsu-shadowwarrior's
// port/sw_tanmatsu.c.

#include "sp_tanmatsu.h"

#include <ctype.h>
#include <errno.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "audio_out.h"
#include "bsp/device.h"
#include "crashlog.h"
#include "display.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "sdlog.h"
#include "sp_input.h"
#include "usb_mouse.h"

// Upstream's headers
#include "globals.h"
#include "video.h"

static const char TAG[] = "supaplex";

// Upstream's main(), renamed by the build (-Dmain=supaplex_main).
int supaplex_main(int argc, char* argv[]);

// The game puts little on the stack. The stack lives in PSRAM.
#define GAME_STACK_SIZE (64 * 1024)

// How long the game gets to stop after the power button.
#define LEAVE_TIMEOUT_MS 5000

static TaskHandle_t game_handle = NULL;

static void (*show_error)(const char* message);

// True from the moment the game is on its way out: it called exit(), or its
// main function returned.
static atomic_bool exiting;

__attribute__((noreturn)) void __wrap_exit(int status);

static void game_task(void* arg) {
    (void)arg;
    ESP_LOGI(TAG, "Starting OpenSupaplex, data in %s", SP_DATA_DIR);
    sdlog_flush();
    char  arg0[] = "OpenSupaplex";
    char* argv[] = {arg0, NULL};
    int   result = supaplex_main(1, argv);
    ESP_LOGI(TAG, "The game returned %d", result);
    __wrap_exit(result);
}

// A failed allocation is logged at once: what was asked for, and what was
// left. At most five lines a second (tanmatsu-shockolate).
static void alloc_failed(size_t size, uint32_t caps, const char* function) {
    static int64_t window;
    static int     count;
    const int64_t  now = esp_timer_get_time();
    if (now - window > 1000000) {
        window = now;
        count  = 0;
    }
    if (++count > 5) {
        return;
    }
    ESP_LOGW(TAG, "Allocation of %u bytes (caps 0x%x) failed in %s; internal %u free (largest %u), PSRAM %u free",
             (unsigned)size, (unsigned)caps, function ? function : "?",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

#ifndef SUPAPLEX_RELEASE
// The game's messages go to a file on the card in the debug build
// (main/main.c). FAT only records the size of a file when it is closed or
// synced: without this the file is empty after a crash.
static void game_messages_sync(void) {
    fflush(stdout);
    fsync(fileno(stdout));
}

// Every two seconds: is the game task alive, and how much memory is left.
static void heartbeat_task(void* arg) {
    (void)arg;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(2000));
        ESP_LOGI(TAG, "alive: internal %u free (largest %u), PSRAM %u free (largest %u), game stack %u bytes left",
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                 (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM),
                 game_handle ? (unsigned)uxTaskGetStackHighWaterMark(game_handle) : 0u);
        sdlog_sync();
        game_messages_sync();
    }
}
#endif

void sp_tanmatsu_start(void (*show_error_function)(const char* message)) {
    show_error = show_error_function;
#if CONFIG_PM_ENABLE
    // The sdkconfig turns on dynamic frequency scaling. A game wants the CPU
    // at full speed all the time, not scaled down whenever a core idles.
    static esp_pm_lock_handle_t pm_lock;
    if (esp_pm_lock_create(ESP_PM_CPU_FREQ_MAX, 0, "supaplex", &pm_lock) == ESP_OK) {
        esp_pm_lock_acquire(pm_lock);
    }
#endif
    heap_caps_register_failed_alloc_callback(alloc_failed);

    // The build stamp: ties a log to a binary.
    char sha[17] = {0};
    esp_app_get_elf_sha256(sha, sizeof(sha));
    ESP_LOGI(TAG, "Build %s, ELF %s", esp_app_get_description()->version, sha);

    BaseType_t res = xTaskCreatePinnedToCoreWithCaps(game_task, "sp-game", GAME_STACK_SIZE, NULL, 5, &game_handle, 0,
                                                     MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (res != pdPASS) {
        ESP_LOGE(TAG, "Could not start the game task");
        if (show_error != NULL) {
            show_error("Not enough memory to start the game.");
        }
        sp_tanmatsu_quit();
    }
    usb_mouse_start();
#ifndef SUPAPLEX_RELEASE
    xTaskCreatePinnedToCore(heartbeat_task, "sp-heartbeat", 3072, NULL, 2, NULL, 1);
    crashlog_watch();
#endif
}

void sp_tanmatsu_quit(void) {
    // Two tasks can get here at the same moment: the game that stops, and
    // the power button's timer. Only the first one does the work.
    static atomic_flag quitting = ATOMIC_FLAG_INIT;
    if (atomic_flag_test_and_set(&quitting)) {
        for (;;) {
            vTaskDelay(portMAX_DELAY);
        }
    }
    ESP_LOGI(TAG, "Quitting to the launcher");
    // A restart while the PPA writes a picture or I2S plays a block can
    // leave the badge on a light-blue screen instead of the launcher
    // (tanmatsu-scummvm). Stop the sound and let the last picture finish
    // first, but do not wait for ever: a game that hangs must still go.
    audio_out_stop();
    if (!display_present_wait_ms(500)) {
        ESP_LOGW(TAG, "The last picture did not finish in 500 ms");
    }
    fflush(stdout);
    fflush(stderr);
    fsync(fileno(stdout));
    sdlog_stop();
    bsp_device_restart_to_launcher();
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

// The power button

// The game looks at gShouldExitGame in its menus and in a level, and then
// leaves as it does when its window is closed: it writes its settings. This
// task waits for that, and then stops waiting.
static void leave_task(void* arg) {
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(LEAVE_TIMEOUT_MS));
    if (!atomic_load(&exiting)) {
        ESP_LOGW(TAG, "The game did not stop in %d ms", LEAVE_TIMEOUT_MS);
        sp_tanmatsu_quit();
    }
    vTaskDelete(NULL);
}

void sp_tanmatsu_leave(void) {
    static atomic_flag asked = ATOMIC_FLAG_INIT;
    if (atomic_flag_test_and_set(&asked)) {
        sp_tanmatsu_quit();
    }
    ESP_LOGI(TAG, "Power button: asking the game to stop");
    // What upstream's handleSystemEvents() does on SDL_QUIT
    gShouldExitLevel = 1;
    gShouldExitGame  = 1;
    // Without the task a second press still works.
    xTaskCreatePinnedToCore(leave_task, "sp-leave", 4096, NULL, 7, NULL, 1);
}

// The game calls exit() when it gives up, through exitWithError()
// (sp_system.c), which keeps the reason here first. On the badge exit()
// means going back to the launcher (linked with -Wl,--wrap=exit).
static char error_text[300];

void sp_tanmatsu_error_text(const char* text) {
    if (text == NULL) {
        return;
    }
    while (isspace((unsigned char)*text)) {
        text++;
    }
    size_t n = strlen(text);
    while (n > 0 && isspace((unsigned char)text[n - 1])) {
        n--;
    }
    if (n == 0) {
        return;
    }
    if (n >= sizeof(error_text)) {
        n = sizeof(error_text) - 1;
    }
    memcpy(error_text, text, n);
    error_text[n] = '\0';
    ESP_LOGE(TAG, "The game stops: %s", error_text);
}

__attribute__((noreturn)) void __wrap_exit(int status) {
    static TaskHandle_t exit_task;

    ESP_LOGI(TAG, "exit(%d)", status);
    if (atomic_exchange(&exiting, true)) {
        // A second exit(). From the task that shows the message: enough,
        // go. From another task: the first one finishes the work.
        if (xTaskGetCurrentTaskHandle() == exit_task) {
            sp_tanmatsu_quit();
        }
        for (;;) {
            vTaskDelay(portMAX_DELAY);
        }
    }
    exit_task = xTaskGetCurrentTaskHandle();

    if (error_text[0] == '\0' && status != 0) {
        sp_tanmatsu_error_text("The game stopped. See stdout.txt and log.txt of the debug build.");
    }
    if (error_text[0] != '\0' && show_error != NULL) {
        // No sound under the message.
        audio_out_stop();
        fflush(stdout);
        fflush(stderr);
        sdlog_flush();
        // Let the picture that is on its way to the panel get there first.
        display_present_wait_ms(500);
        // show_error waits for a key itself.
        sp_input_stop();
        show_error(error_text);
    }
    sp_tanmatsu_quit();
    for (;;) {
    }
}

// ESP-IDF has no working directory, and the game opens everything by
// relative paths: "LEVELS.DAT", "audio/music-adlib.xm", "SUPAPLEX.CFG".
// This wrapper (-Wl,--wrap=fopen) gives a relative path a folder:
//  - to write: SP_DATA_DIR;
//  - to read: SP_DATA_DIR, and SP_BUNDLE_DIR when the file is not there.
//    So the player's own files (settings, saved games, other levels) come
//    first, and the data of the app repository package fills in the rest.
// Absolute paths pass unchanged. A backslash becomes a slash. fopen() is the
// only file call of upstream's code (file.c, lib/ini/ini.c).

#define PATH_SIZE 256

FILE* __real_fopen(const char* path, const char* mode);

// Puts `dir` in front of `path`. False when it does not fit.
static bool make_path(char* buf, size_t size, const char* dir, const char* path) {
    while (path[0] == '.' && (path[1] == '/' || path[1] == '\\')) {
        path += 2;
    }
    int n = snprintf(buf, size, "%s/%s", dir, path);
    if (n < 0 || n >= (int)size) {
        errno = ENAMETOOLONG;
        return false;
    }
    for (int i = 0; i < n; i++) {
        if (buf[i] == '\\') {
            buf[i] = '/';
        }
    }
    return true;
}

FILE* __wrap_fopen(const char* path, const char* mode) {
    if (path == NULL || mode == NULL || path[0] == '/') {
        return __real_fopen(path, mode);
    }
    char buf[PATH_SIZE];
    if (!make_path(buf, sizeof(buf), SP_DATA_DIR, path)) {
        return NULL;
    }
    FILE* f = __real_fopen(buf, mode);
    const bool read_only = mode[0] == 'r' && strchr(mode, '+') == NULL;
    if (f != NULL || !read_only || errno != ENOENT) {
        return f;
    }
    if (!make_path(buf, sizeof(buf), SP_BUNDLE_DIR, path)) {
        return NULL;
    }
    // Sets errno to ENOENT again when the file is not there either: that is
    // how readConfig() knows there are no settings yet.
    return __real_fopen(buf, mode);
}

bool sp_tanmatsu_have_file(const char* name) {
    static const char* const dirs[] = {SP_DATA_DIR, SP_BUNDLE_DIR};
    for (size_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++) {
        char        buf[PATH_SIZE];
        struct stat st;
        if (make_path(buf, sizeof(buf), dirs[i], name) && stat(buf, &st) == 0 && !S_ISDIR(st.st_mode)) {
            return true;
        }
    }
    return false;
}
