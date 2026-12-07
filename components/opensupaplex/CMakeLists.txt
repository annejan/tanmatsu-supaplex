# OpenSupaplex as an ESP-IDF component.
#
# The game comes from the open-supaplex/ submodule, unchanged. Upstream's
# linux/Makefile builds src/*.c, src/lib/ini/ini.c, null/virtualKeyboard.c
# and one platform layer: sdl2/*.c and sdl_common/*.c. port/ takes the place
# of that platform layer, with the same functions (video.h, audio.h,
# keyboard.h, controller.h, touchscreen.h, system.h). shim/SDL.h has the
# three SDL names that utils.c and logging.c use.

set(U ${CMAKE_CURRENT_LIST_DIR}/open-supaplex/src)

if(NOT EXISTS ${U}/supaplex.c)
    message(FATAL_ERROR "OpenSupaplex is missing. Run: git submodule update --init")
endif()

set(game_srcs
    ${U}/animations.c
    ${U}/buttonBorders.c
    ${U}/commandLineParser.c
    ${U}/conditionals.c
    ${U}/config.c
    ${U}/demo.c
    ${U}/file.c
    ${U}/globals.c
    ${U}/graphics.c
    ${U}/input.c
    ${U}/logging.c
    ${U}/menu.c
    ${U}/savegame.c
    ${U}/supaplex.c
    ${U}/utils.c
    ${U}/lib/ini/ini.c
    ${U}/null/virtualKeyboard.c
)

# The platform layer, and the pieces shared with the other Tanmatsu ports
# (display.c, audio_out.c, sdlog.c, crashlog.c, usb_mouse.c).
set(port_srcs
    port/audio_out.c
    port/crashlog.c
    port/display.c
    port/sdlog.c
    port/sp_audio.c
    port/sp_input.c
    port/sp_system.c
    port/sp_tanmatsu.c
    port/sp_video.c
    port/usb_mouse.c
)

idf_component_register(
    SRCS ${game_srcs} ${port_srcs}
    INCLUDE_DIRS port
    PRIV_REQUIRES badge-bsp badge_hid esp_driver_i2s esp_driver_ppa esp_lcd esp_mm esp_pm esp_timer esp_app_format libxmp
    LDFRAGMENTS linker.lf
)

# Upstream's folders hold names such as config.h, input.h, menu.h and
# utils.h. Give them as -iquote, for #include "..." only, so that no
# ESP-IDF header finds them (scaffold.md of the port-game skill).
target_compile_options(${COMPONENT_LIB} PRIVATE -iquote${U})

# Options for upstream's sources:
#  - no warnings: upstream code is not ours to fix;
#  - -fsigned-char: x86 is upstream's reference (its replay tests);
#    on RISC-V char is unsigned.
set_source_files_properties(${game_srcs} PROPERTIES COMPILE_OPTIONS "-w;-fsigned-char")

# Upstream's main() is the game's entry. ESP-IDF's is app_main(), but keep
# the name free anyway: port/sp_tanmatsu.c starts supaplex_main() on a task.
set_property(SOURCE ${U}/supaplex.c APPEND PROPERTY COMPILE_DEFINITIONS main=supaplex_main)

# utils.c and logging.c use SDL for byte order and logging. With HAVE_SDL2
# they include <SDL.h>, which is shim/SDL.h here.
set_property(SOURCE ${U}/utils.c ${U}/logging.c APPEND PROPERTY COMPILE_DEFINITIONS HAVE_SDL2=1)
set_property(SOURCE ${U}/utils.c ${U}/logging.c APPEND PROPERTY COMPILE_OPTIONS -I${CMAKE_CURRENT_LIST_DIR}/shim)

target_compile_options(${COMPONENT_LIB} PRIVATE -O2)

# exit() goes back to the launcher, and relative paths are taken from the
# game's folder on the SD card (port/sp_tanmatsu.c).
foreach(sym exit fopen)
    target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=${sym}")
endforeach()
# Keep a crash report for the next run (port/crashlog.c)
if(NOT SUPAPLEX_RELEASE)
    target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=esp_panic_handler")
endif()
