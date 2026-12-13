# Developing CORE5

**English** · [Français](../fr/developpement.md) · Back to the
[README](../../README.md)

CORE5 is written in C99 with LVGL. The screens (`src/ui/`) and the
application (`src/app/`) are the same in the desktop simulator and in the
Tab5 firmware; only what touches the board lives in `firmware/main/tab5_*.c`.
The project rules (in French) are in [AGENTS.md](../../AGENTS.md); the Tab5's
hardware limits, to check every proposal against, in
[CONTRAINTES_TAB5.md](../CONTRAINTES_TAB5.md).

## Get the sources

```sh
git clone --recursive https://github.com/Pierre747/Core5.git
cd Core5
git checkout dev/core5
```

The `lvgl/` and `FreeRTOS/` submodules must be at their recorded revisions
(`git submodule update --init --recursive`). The generated fonts are in the
repository: neither npm nor system fonts are needed to build.

## The simulator

Requirements: a C compiler, CMake, a build tool (make or Ninja) and SDL2 with
its headers. Python 3 runs the UTF-8/NFC test. Validated on CachyOS Linux;
the Windows and macOS support inherited from the upstream port is not
validated.

```sh
cmake -S . -B build
cmake --build build -j 4
ctest --test-dir build --output-on-failure
./bin/main
```

In VS Code, open `simulator.code-workspace`, pick **Debug LVGL demo with
gdb** and press **F5**.

The logical resolution is always 1280 × 720, like the Tab5. For a smaller
window: `-DMESHCORE_SIMULATOR_ZOOM=0.75` at configure time (`1.0`, `0.75` or
`0.5`), or at launch `MESHCORE_SIMULATOR_ZOOM=0.75 ./bin/main`.
`MESHCORE_SIMULATOR_SIZE=320x480 ./bin/main` shows the compact layout, which
the tests keep working.

### Mouse and keyboard

The simulator mimics the touch screen:

- **wheel** (or two fingers on a touchpad) scrolls the area under the
  pointer; over the map it zooms. Shift + wheel scrolls sideways;
- **left-button drag** scrolls like a finger, even from a button (which is
  then not triggered); the scrollbar can be grabbed;
- **Escape** closes the topmost sheet, menu or editor (with a confirmation
  when typed text would be lost); a click outside closes it too;
- the computer keyboard types into the open field; **Ctrl+V / C / X / A**,
  arrows, Home, End and Shift work as usual, with the system clipboard;
- sensitive fields (API keys, Wi-Fi password, channel key, room password)
  are masked, with an eye to show them; copy and cut are refused there;
- **F2** and **F3**: lost acknowledgements and demo QR code.

The simulator uses made-up mesh data; the Tab5 never does.

### Map diagnostics

`MESHCORE_MAP_DEBUG=1 ./bin/main` traces every map step in the terminal
(basemap, requests, HTTP status, decoding, cache), never a key.
`./bin/core5_map_probe carto` (or `geoapify`) tests one real tile with your
key, typed without echo. See [MAPS.md](../MAPS.md) (French).

## Tests

`ctest` runs about sixty tests: model and companion protocol, history,
storage, maps, every screen at 1280 × 720 and 320 × 480, interactions and
rendering. Every change comes with its tests.

AddressSanitizer and UndefinedBehaviorSanitizer run in a separate build
directory, so that `build/` and F5 stay untouched:

```sh
cmake -S . -B build/sanitizers \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DLV_BUILD_CONF_PATH=tests/lv_conf_sanitizers.h \
  '-DCMAKE_C_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' \
  '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' \
  '-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined'
cmake --build build/sanitizers -j 4
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 \
  ctest --test-dir build/sanitizers --output-on-failure
```

Screenshots of every screen: `build/tests/capture_vector_v3 <folder>` writes
BMP files (in French; `CORE5_TEST_LANG=en` for English). The images of the
documentation come from there.

## The Tab5 firmware

### ESP-IDF, once

ESP-IDF **v5.5.6**. On Arch or CachyOS:

```sh
sudo pacman -S --needed git wget flex bison gperf python cmake ninja ccache dfu-util libusb
mkdir -p ~/esp && cd ~/esp
git clone -b v5.5.6 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf && ./install.sh esp32p4
```

Then in every terminal used to build: `. ~/esp/esp-idf/export.sh`
(`export.fish` with Fish).

### Build and flash

```sh
cd firmware
idf.py set-target esp32p4     # the first time only
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

The first build downloads the screen, touch and Wi-Fi drivers
(`main/idf_component.yml`). `Ctrl+]` leaves the monitor. Without access to
the component registry, the drivers can be given by hand: see “Construction
hors ligne” in [FIRMWARE_TAB5.md](../FIRMWARE_TAB5.md).

The firmware is built for ESP32-P4 revisions 1.x. For a revision 3.x chip,
set `CONFIG_ESP32P4_SELECTS_REV_LESS_V3=n` in `firmware/sdkconfig.defaults`,
delete `firmware/sdkconfig` and build again.

### A package like the Releases

The release package holds `bootloader/bootloader.bin`,
`partition_table/partition-table.bin`, `core5_tab5.bin` and `flash_args`
from the build folder, the complete image
(`esptool --chip esp32p4 merge-bin -o core5-complet.bin @flash_args`), the
language packs `lang/*.lang`, `tools/core5_log.py` and a `SHA256SUMS` of
all of them. The app version printed at start is the Git commit: build
after committing.

## Languages

The interface is written in US English in the code: every text goes through
`_("…")` (or `N_("…")` in a table), from `src/app/meshcore_i18n.h`. A
language pack, `lang/<code>.lang`, holds a header (`@code`, `@name`,
`@decimal`, `@date`, `@version`) and `msgid "English"` / `msgstr
"translation"` pairs; the printf conversions (`%s`, `%u`…) must stay the same
and in the same order.

`python3 tools/i18n/check.py` lists the texts of the code missing from each
pack. When a version adds texts, raise `MESHCORE_CORE5_TEXTS_VERSION` in
`src/app/meshcore_version.h`: older packs are then reported in the Options.

## Fonts

The fonts are chosen in one place, `src/ui/meshcore_typography.c`. The C
resources in `src/ui/fonts/` are generated by `tools/fonts/generate.py`,
never edited by hand; sources and licenses are in
[assets/fonts/README.md](../../assets/fonts/README.md) (French).

## Contributing

- Work on a branch from `dev/core5`; `main` is never changed directly.
- One change at a time, with its tests, no new warning, the tests passing in
  both builds.
- Note what a version changes in [CHANGELOG.md](../../CHANGELOG.md) and
  [CHANGELOG.fr.md](../../CHANGELOG.fr.md), and keep the
  [user guide](user-guide.md) up to date.
- Everything stays compatible with the MeshCore companion protocol.
- No key, password or position in the logs, even partly.
