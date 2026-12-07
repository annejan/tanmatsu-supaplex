// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// OpenSupaplex on the Tanmatsu: how the application starts the game and how
// the game gets back to the launcher.

#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Where the SD card is mounted, and the game's folder on it. The game writes
// its settings, players and saved games there, and reads its data
// (LEVELS.DAT, GFX.DAT, audio/ and the rest) from there first. The player
// sees the folder as /supaplex on the card.
#define SP_SD_MOUNT "/sd"
#define SP_FOLDER   "/supaplex"
#define SP_DATA_DIR SP_SD_MOUNT SP_FOLDER

// The app's own folder when the launcher installs it from the app
// repository onto the SD card. The repository package brings the freeware
// game data along as assets, so a file that is not in SP_DATA_DIR is read
// from here. The launcher empties this folder when it updates the app: the
// game never writes here.
#define SP_BUNDLE_DIR SP_SD_MOUNT "/apps/com.annejan.supaplex"

// Is `name` (a path in the game's folder, such as "LEVELS.DAT") in
// SP_DATA_DIR or SP_BUNDLE_DIR?
bool sp_tanmatsu_have_file(const char* name);

// Starts the game on a task of its own and returns at once. The display, the
// audio codec and the SD card must be up, and the card mounted at
// SP_SD_MOUNT. `show_error` shows a text on the panel and waits until the
// player has read it. The game calls it when it has to stop.
void sp_tanmatsu_start(void (*show_error)(const char* message));

// Goes back to the launcher at once. Does not return.
void sp_tanmatsu_quit(void);

// The power button. The first call asks the game to stop, as closing its
// window does on a desktop, so that it writes its settings. A second call
// goes back to the launcher at once, and so does a game that has not
// stopped after five seconds. Any task may call this.
void sp_tanmatsu_leave(void);

// Remembers why the game stops. exit() shows the text on the panel before it
// goes back to the launcher. An empty text changes nothing.
void sp_tanmatsu_error_text(const char* text);

#ifdef __cplusplus
}
#endif
