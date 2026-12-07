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

The data of Supaplex is freeware, and OpenSupaplex has it in its `resources`
folder. The app binary does not contain it, but the app repository package
brings it along: install Supaplex from the launcher onto the SD card, and the
launcher puts the data in `/sd/apps/com.annejan.supaplex`. The package is
8.8 MB, too large for the internal storage, so it installs to the SD card
only.

The game reads its data from `/supaplex` on the SD card first, and then from
the app's folder. So you can also put the data in `/supaplex` yourself, with a
card reader or with badgelink:

```
make install-data DEVICE=tanmatsu     # to /sd/supaplex
make install-bundle DEVICE=tanmatsu   # to /sd/apps/com.annejan.supaplex, as the launcher does
```

The game writes its settings (`SUPAPLEX.CFG`, `ADVANCED.CFG`), its players
(`PLAYER.LST`), its hall of fame and its saved game to `/supaplex`. The
launcher empties the app's folder when it updates the app, so nothing is kept
there.

`python3 tools/bundle.py <app folder>` writes the asset list into
`metadata/metadata.json` and copies the data into an app repository checkout.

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
