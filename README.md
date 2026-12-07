# Supaplex for Tanmatsu

[Supaplex](https://en.wikipedia.org/wiki/Supaplex) (1991) on the Tanmatsu and
Konsool badges, with music and sound. The game is
[OpenSupaplex](https://github.com/sergiou87/open-supaplex) by Sergio Padrino,
a reimplementation in C of the DOS game. It is a git submodule and is not
changed. `components/opensupaplex/port/` has the platform layer for the badge,
in place of upstream's SDL layer.

The picture is 320x200, scaled to 640x480 on the panel. The music comes from
upstream's XM files and plays through [libxmp](https://github.com/libxmp/libxmp).

## Game data

The app does not contain game data. The data of Supaplex is freeware, and
OpenSupaplex has it in its `resources` folder. Put it in `/supaplex` on the
SD card:

```
make install-data DEVICE=tanmatsu
```

This uses badgelink to copy the `.DAT`, `.BIN`, level and `audio/` files from
`components/opensupaplex/open-supaplex/resources` to the card. You can also
copy the folder's contents to `/supaplex` on the card with a card reader.

The game writes its settings (`SUPAPLEX.CFG`, `ADVANCED.CFG`), its players
(`PLAYER.LST`), its hall of fame and its saved game to the same folder.

## Keys

In a level:

| Key | Action |
| --- | --- |
| Arrows | Move Murphy |
| Any space bar + arrow | Take or push without moving |
| Any space bar, held | Drop a red disk |
| Esc or P | Pause menu: resume, options, exit the level or the game. Arrows, Enter and Esc work it |
| Right Shift | Show the number of red disks left |
| Enter | Show or hide the game panel |
| F1 to F6 | The game's F keys |
| Fn + F1 to F4 | F7 to F10 |
| Fn + F6 | F12 |
| Fn + `-` and Fn + `=` | Game speed down and up (keypad minus and plus) |
| Fn + F | Show the frame rate |
| Volume keys | Speaker volume |
| Power button | Leave the game. Press it again to leave at once |

In the menus, the arrow keys move the pointer. The left space bar is the left
mouse button and the right space bar is the right button. The middle space bar
is the space bar. A USB mouse works too, and so does a USB keyboard. Esc in the
main menu leaves the game.

The other Fn keys: Backspace is Delete, Tab is Insert, and the arrows are
Page Up, Page Down, Home and End. Fn + `/` is keypad slash.

## Build and install

You need ESP-IDF v6.0.2 (`make prepare` gets it) and badgelink
(`make badgelink`).

```
git clone --recursive https://github.com/annejan/tanmatsu-supaplex
cd tanmatsu-supaplex
make build DEVICE=tanmatsu            # debug build
make build DEVICE=tanmatsu RELEASE=1  # release build
make install DEVICE=tanmatsu          # upload the app over badgelink
make install-data DEVICE=tanmatsu     # upload the game data to the SD card
make run DEVICE=tanmatsu              # start it
```

Use `DEVICE=konsool` for the Konsool.

The debug build writes `log.txt` and `stdout.txt` to `/supaplex` on the card,
and keeps a crash report for the next start. The release build has none of
this.

## Licence

OpenSupaplex is under the GNU General Public License, version 3. The port is
under the GNU General Public License, version 3 or later. libxmp is under the
MIT licence. See `LICENSE` and `REUSE.toml`. The game data belongs to its
original authors.
