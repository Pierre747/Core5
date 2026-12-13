# CORE5

**English** · [Français](README.fr.md)

**A stand-alone MeshCore terminal for the M5Stack Tab5.** CORE5 turns the
Tab5 and an M5Stack Unit C6L LoRa radio into a complete off-grid messenger:
channels, direct messages, rooms, repeaters, a map of the mesh and a 5-inch
touch interface. No phone and no app are needed.

![CORE5 home screen](docs/images/en/home.png)

> **Status: beta (0.9.19, December 2026).** CORE5 runs every day on a real
> Tab5 and Unit C6L. The first public GitHub Release is planned with 0.9.20.
> See the [changelog](CHANGELOG.md) for what changed in each version.

## What it does

**Messaging**
- Channels (Public, hashtag channels, private channels shared by QR code),
  direct messages and rooms (with password).
- Delivery ticks for direct messages, automatic resend (up to 3 tries, the
  last by flood, then again when the contact is heard).
- For channel messages: how many times a repeater relayed yours.
- Encrypted message history kept across restarts (200 messages per
  conversation), unread badges, notification banner and chime, Do not disturb
  (also on a daily schedule).

**Network and contacts**
- Discover and Advertise, contacts by kind (clients, repeaters, rooms,
  sensors), search by name or key, favorites, up to 500 nodes.
- Node sheet: signal, battery, distance, repeater status and sensor
  telemetry, **trace-route** with the SNR of each hop.
- Automatic advert, position in adverts (none, approximate, exact), auto-add
  and clean-up of inactive contacts, radio survey (noise floor, RSSI, SNR,
  airtime).
- LoRa settings from the 27 MeshCore presets, path identifiers of 1 to 3
  bytes.
- QR codes: show your contact or a channel, scan someone else's with the
  Tab5's camera.

**Map and position**
- Works without any key: OpenStreetMap dark (default) or light. CARTO Dark
  Matter and Geoapify with your own key, and your own tiles on the microSD.
- MeshCore nodes at their advertised positions, pinch to zoom, momentum.
- GPS (M5Stack GPS v2.1 on the M5-Bus), fixed position, or an approximate
  zone from the Internet address (never sent on the mesh).
- Home radar with the 12 nodes heard most recently at their real bearing
  and distance.

**The device**
- Wi-Fi through the Tab5's own ESP32-C6, network time for the Tab5 and the
  radio, automatic time zone from the position.
- Interface in US English; French and Spanish language packs downloaded
  from the Options.
- QWERTY, AZERTY or QWERTZ keyboard with emoji, 12- or 24-hour clock, night
  vision theme, screensaver, PIN code, battery curve with remaining time.
- Start-up screen, memory and storage pages, backups of the settings,
  automatic check for new versions on GitHub.

## Screenshots

From the CORE5 simulator, which draws exactly the Tab5's screens (1280 × 720).
The data in them is simulated.

| | |
| --- | --- |
| ![Messages](docs/images/en/messages.png) **Messages**: channels, direct messages, rooms | ![Conversation](docs/images/en/conversation.png) **A conversation** with delivery ticks |
| ![Contacts](docs/images/en/contacts.png) **Contacts** with search | ![Trace-route](docs/images/en/trace-route.png) **Node sheet** with a trace-route |
| ![Options](docs/images/en/options.png) **Options** in tiles, quick settings on top | ![Storage](docs/images/en/storage.png) **Storage**: what CORE5 keeps, clean-ups |
| ![Start-up](docs/images/en/boot-screen.png) **Start-up screen** | ![Diagnostics](docs/images/en/diagnostics.png) **Diagnostics**: memory gauges |

## What you need

| | |
| --- | --- |
| **Required** | An **M5Stack Tab5** (ESP32-P4; any of its three screens: ILI9881C, ST7123 or ST7121) |
| **Required** | An **M5Stack Unit C6L** on the Tab5's Grove port, running a MeshCore **companion** firmware in Grove mode (115 200 baud; tested with MeshCore 1.19). A one-click [web flasher for the Unit C6L](https://pierre747.github.io/meshcore-m5stack-unit-c6l/) installs it from Chrome or Edge |
| Optional | A **microSD** card (FAT32): map tiles, logs, and the reference copy of settings and history. Without one, everything but the map tiles is kept in the Tab5's memory |
| Optional | An **M5Stack GPS v2.1** module on the M5-Bus (switches 2 and 7 ON) |
| Optional | A Wi-Fi network: map tiles, network time, language packs, update check |

CORE5 talks to the radio only through official commands of the MeshCore
companion protocol: it stays compatible with every MeshCore device and app.

## Install

1. **Download** the latest package from
   [Releases](https://github.com/Pierre747/Core5/releases) and unzip it.
2. **Install esptool** once: `pip install esptool` (Python 3).
3. **Keep a copy of the factory firmware** (recommended, a few minutes):
   ```sh
   esptool --chip esp32p4 -p PORT read-flash 0 0x1000000 tab5-factory.bin
   ```
4. **Check and flash**, from the unzipped folder:
   ```sh
   sha256sum -c SHA256SUMS
   esptool --chip esp32p4 -p PORT -b 460800 write-flash @flash_args
   ```
   On macOS, check with `shasum -a 256 -c SHA256SUMS`.
   `PORT` is `/dev/ttyACM0` on Linux, `/dev/cu.usbmodem…` on macOS,
   `COM3` (or another number) on Windows. If flashing does not start, hold
   BOOT, press RESET, release BOOT, and try again.
5. **Start**: the Tab5 shows the CORE5 start-up screen, then Home. The radio
   is found on its own.

Nothing touches the chip's eFuses: you can always go back to the factory
firmware with `esptool --chip esp32p4 -p PORT write-flash 0 tab5-factory.bin`.

The [user guide](docs/en/user-guide.md) explains each screen, the first
settings and what to do when something goes wrong.

## Updating

For now, a new version is flashed over USB the same way. CORE5 checks GitHub
Releases once a day and tells you when a new version is out. Updating from
the Options over Wi-Fi, with signed images, is the next step (0.9.20).

## Privacy and security

- API keys, Wi-Fi passwords and the message history are encrypted with a key
  derived from this Tab5's chip: the microSD read elsewhere shows nothing.
- The PIN is stored as a salted, stretched hash, never in clear.
- No key, password or position ever appears in the logs, even partly.
- The approximate position from the Internet address stays on the Tab5: it is
  never advertised on the mesh.
- The PIN protects the screen, not the card: whoever has both the Tab5 and
  its microSD can read them. Flash encryption and secure boot are not used.

## Known limitations

- Updates are done over USB until 0.9.20.
- 10 conversations at most (channels, direct messages and rooms together);
  500 nodes, 200 messages per conversation.
- Bluetooth keyboards and mice are not available yet (no driver on the Tab5).
- The interface cannot be scaled up; text is sized for the Tab5's 5-inch
  screen.
- At start, the serial log shows a version warning from the ESP32-C6 Wi-Fi
  chip (`major version mismatch`): it is expected, Wi-Fi works with the
  factory firmware of the C6, which CORE5 never updates.
- Built for ESP32-P4 chip revisions 1.x, the revision of the Tab5 units
  tested so far (`esptool` prints it). A revision 3.x chip needs a rebuild
  (see [development](docs/en/development.md)).

## Documentation

- [User guide](docs/en/user-guide.md): install, first start, every screen,
  troubleshooting.
- [Changelog](CHANGELOG.md): major and minor changes of each version.
- [Development](docs/en/development.md): build the simulator and the
  firmware, run the tests.
- Technical notes, in French: [firmware](docs/FIRMWARE_TAB5.md),
  [maps](docs/MAPS.md), [data model](docs/DATA_MODEL.md),
  [interface architecture](docs/UI_ARCHITECTURE.md),
  [Tab5 hardware limits](docs/CONTRAINTES_TAB5.md).

## Build from source

CORE5 is written in C99 with [LVGL](https://lvgl.io). The same screens run in
a desktop simulator (SDL2) and on the Tab5 (ESP-IDF 5.5).

```sh
cmake -S . -B build
cmake --build build -j 4
ctest --test-dir build --output-on-failure
./bin/main
```

The firmware, the tests with sanitizers and the simulator's controls are
described in [docs/en/development.md](docs/en/development.md).

## License and credits

Original CORE5 code is **MIT licensed**; see [LICENSE](LICENSE). Copyright
2026 is collectively attributed to “MeshCore T5 contributors”; this does not
claim that a legal organization exists. The original simulator port
([lvgl/lv_port_pc_vscode](https://github.com/lvgl/lv_port_pc_vscode)) retains
its [MIT notice](licence.txt). LVGL, FreeRTOS, ESP-IDF, SDL and the other
third-party components keep their own licenses. The Oxanium and Rajdhani
**TTFs and the C font resources generated from them** remain under the **SIL
Open Font License 1.1** and are not relicensed under MIT. Details:
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

CORE5 is an independent project. [MeshCore](https://github.com/meshcore-dev/MeshCore)
is the open LoRa mesh protocol and firmware it speaks to. Map data ©
OpenStreetMap contributors; CARTO and Geoapify tiles under their own terms
([docs/MAPS.md](docs/MAPS.md)).
