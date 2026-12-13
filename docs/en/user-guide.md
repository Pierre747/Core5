# CORE5 user guide

**English** · [Français](../fr/guide-utilisateur.md) · Back to the
[README](../../README.md)

This guide is for CORE5 0.9.19 on the M5Stack Tab5. It follows the order in
which you meet things: installing, the first start, then each screen.

- [1. Before you start](#1-before-you-start)
- [2. Install CORE5](#2-install-core5)
- [3. First start](#3-first-start)
- [4. Moving around](#4-moving-around)
- [5. Home](#5-home)
- [6. Messages](#6-messages)
- [7. Contacts](#7-contacts)
- [8. Map](#8-map)
- [9. Options](#9-options)
- [10. Your data](#10-your-data)
- [11. Troubleshooting](#11-troubleshooting)

## 1. Before you start

You need:

- an **M5Stack Tab5**;
- an **M5Stack Unit C6L** plugged into the Tab5's **Grove port**, running a
  MeshCore **companion** firmware whose serial link uses the Grove connector
  (115 200 baud). CORE5 is the client: it replaces the phone app, the radio
  does the LoRa work;
- a computer with Python 3 and a USB-C data cable.

**Prepare the Unit C6L** with the [web flasher for the Unit C6L](https://pierre747.github.io/meshcore-m5stack-unit-c6l/),
from Chrome, Edge or Opera on a computer (not Firefox, Safari or a phone):

1. **Unplug the Grove cable** from the Tab5 first: the radio's serial lines
   are 3.3 V only.
2. Connect the Unit C6L to the computer by USB and hold its **Reset** button
   (left side) for 2 seconds to enter download mode.
3. Choose **Update firmware** (keeps keys, contacts and settings) or
   **Fresh install / Recovery** (erases everything), then the serial port.
4. Once done, set the interface to Grove (Settings › Interfaces › Mode ›
   Grove, as the flasher page explains), then plug the Unit C6L back into
   the Tab5's Grove port.

Useful but optional: a **microSD card** (FAT32), an **M5Stack GPS v2.1**
module on the M5-Bus (switches 2 and 7 ON, all others OFF; fit it with the
Tab5 off), and a **Wi-Fi network**.

## 2. Install CORE5

1. Download the latest package from
   [Releases](https://github.com/Pierre747/Core5/releases) and unzip it. It
   holds the firmware, `flash_args`, a complete image
   (`…-complet.bin`), the language packs (`lang/`), `core5_log.py` and
   `SHA256SUMS`.
2. Install esptool: `pip install esptool`.
3. Plug the Tab5 into the computer. Its port is `/dev/ttyACM0` on Linux
   (if access is refused: `sudo usermod -aG uucp $USER`, or `dialout` on
   Debian and Ubuntu, then log in again), `/dev/cu.usbmodem…` on macOS,
   `COMx` on Windows.
4. **First time only**, keep a full copy of the factory firmware (16 MB, a
   few minutes):
   ```sh
   esptool --chip esp32p4 -p PORT read-flash 0 0x1000000 tab5-factory.bin
   ```
5. Check the files, then flash:
   ```sh
   sha256sum -c SHA256SUMS
   esptool --chip esp32p4 -p PORT -b 460800 write-flash @flash_args
   ```
   If esptool cannot connect: hold **BOOT**, press **RESET**, release
   **BOOT**, run the command again.

Flashing CORE5 keeps your settings, keys and history: they live on the
microSD or in a part of the Tab5's memory that flashing does not touch.
Nothing touches the eFuses; to go back to the factory firmware:
`esptool --chip esp32p4 -p PORT write-flash 0 tab5-factory.bin`.

## 3. First start

![Start-up screen](../images/en/boot-screen.png)

The **start-up screen** lists each step: screen, storage, speaker, keys,
Wi-Fi module, screens, message history, GPS and LoRa radio. A **green** dot
means done; **amber** means the Tab5 goes on without it (no microSD, no GPS…);
**violet** means under way. The Wi-Fi and the radio go on starting in the
background after Home appears.

Then, in this order:

1. **The radio.** The pill at the top right of each page says *MODULE
   CONNECTED* once the Unit C6L answers. CORE5 reads its name, its LoRa
   settings, its contacts and its channels. *NO MODULE*: see
   [Troubleshooting](#11-troubleshooting).
2. **Your name.** Options › Profile and adverts. It is the name others see.
3. **The LoRa settings.** Options › LoRa radio › EDIT: pick the MeshCore
   preset used around you (for example *EU/UK (Narrow)*). Every node that talks
   to you must use the same frequency, bandwidth, spreading factor and coding
   rate.
4. **Wi-Fi** (optional). Options › Wi-Fi: pick your network, type the
   password. The time is then set from the network for the Tab5 and the
   radio.
5. **Language** (optional). The interface is in US English. Options ›
   Keyboard and language › Language: **GET Français** or **GET Español**
   downloads the pack, then **RESTART**. Without Internet, copy `lang/fr.lang`
   from the package into `core5/lang/` on the microSD.
6. **Advertise.** Contacts › **ADVERTISE** tells the nodes in range that you
   exist (long press: by flood, through the repeaters).

## 4. Moving around

- The **rail on the left** switches between Home, Messages, Contacts, Map
  and Options.
- The **status bar** at the top shows the clock, Wi-Fi and battery, and two
  small icons: a crossed bell (Do not disturb) and a crossed cloud
  (Offline).
- Lists scroll with a finger. A **long press** opens extra actions (on a
  message, a conversation or a contact).
- A **banner** at the top announces a new message, a new contact or a new
  version; touch it to go there.
- The keyboard has letters, digits, symbols (`?123`, then `#+=`) and emoji.
  Shift twice locks capitals.

## 5. Home

![Home](../images/en/home.png)

- The **LoRa settings** in use: frequency, spreading factor (SF), coding
  rate (CR) and bandwidth (BW).
- The **radar**: the 12 nodes heard most recently, at their real bearing
  (north up) and distance from your GPS or fixed position. Without a position
  of the Tab5, they all sit on the edge with a note.
- The **network** panel: nodes heard in the last hour, the last signal,
  unread messages, your last advert, and an **ADVERT** button.

## 6. Messages

![Messages](../images/en/messages.png)

Three cards sort the conversations: **CHANNELS**, **DM** (direct messages)
and **ROOMS**. Each shows how many conversations it holds; a **pink badge**
counts the unread messages. **ALL READ** clears them.

**Channels** are broadcasts without a delivery receipt. **+ CHANNEL** offers:

- the **Public** channel, open to all;
- a **#hashtag channel**: by its name, readable by whoever knows it;
- **create a private channel**: a key is generated here, to share by QR
  code;
- **join a private channel**: with its name and 32-character key, or by
  scanning its QR code with the Tab5's camera.

Under a message you sent to a channel, CORE5 shows how many times a repeater
relayed it. If none was heard within 30 s, the bubble turns red: **long
press › RESEND**.

**Direct messages** have a delivery receipt (two ticks). Without one, CORE5
sends again by itself, up to 3 times (the last by flood through the
repeaters), then waits for the contact to be heard and tries again. You can
always **long press › RESEND**.

**Rooms** are room servers that keep the history; CORE5 asks for the
password the first time.

![A conversation](../images/en/conversation.png)

- Each conversation keeps its last **200 messages**; 50 are shown,
  **EARLIER MESSAGES** at the top loads 50 more.
- **Long press on a message**: resend, or delete it from this Tab5 (not from
  the others).
- **Long press on a conversation**: delete its history, or remove the
  channel.
- At most **10 conversations** in all.
- The counter beside the field shows how many characters are left.

## 7. Contacts

![Contacts](../images/en/contacts.png)

- **DISCOVER** looks for the nodes in direct range; **ADVERTISE** announces
  you (long press: flood).
- Three cards: **CLIENTS** (companions and apps), **REPEATERS**, **ROOMS**;
  sensors appear in the list with their own mark.
- **Search** by name or start of key (for example `C005`).
- **MY QR** shows your contact as a QR code; **SCAN** reads someone else's.
- Up to 500 nodes are kept; the list shows 40 at a time.

**Touch a node** to open its sheet:

![Node sheet](../images/en/trace-route.png)

- signal (RSSI, SNR), hops, last advert, advertised position and distance;
- **ADD TO FAVORITES**: a favorite is never removed by the clean-up of
  inactive contacts;
- **TRACE-ROUTE**: follows the route the radio knows to this node and back,
  with the SNR at each hop (only repeaters relay a trace);
- **ASK FOR STATUS** (repeater: battery, noise, packets, airtime, uptime) or
  **ASK FOR READINGS** (sensor);
- **ADD TO CONTACTS** for a node heard but not kept by the radio.

## 8. Map

- The default basemap is **OpenStreetMap dark**, without any key. With your
  own key, **CARTO Dark Matter** or **Geoapify**; your own tiles can also be
  put on the microSD (`core5/maps`, see [MAPS.md](../MAPS.md), in French).
- Drag to move, **pinch** to zoom, **+** and **−**, and the arrow to come
  back to your position.
- MeshCore nodes appear at the position they advertise: disc = client,
  diamond = repeater, square = room, triangle = sensor. Hollow: heard but not
  in your contacts; faded: no news for a day. Touch one for its sheet.
- Your position comes from the **GPS**, a **fixed position** (Options ›
  Position and map), or an **approximate area** from your Internet address
  when there is neither (shown as an area, never sent on the mesh).
- Tiles are kept in a cache on the microSD; Options › Storage and backups ›
  Content shows its size and can empty it.

## 9. Options

![Options](../images/en/options.png)

At the top, **quick settings** in one touch: Wi-Fi, GPS, Night vision, Do not
disturb and Offline (no Internet request at all). Below, one tile per page:

| Page | What you set there |
| --- | --- |
| Profile and adverts | name, public key, automatic advert, position in adverts |
| LoRa radio | MeshCore preset, power, path identifiers, radio survey |
| Contacts | auto-add, clean-up of inactive contacts |
| Notifications | sounds, volume, touch click, Do not disturb (also scheduled), new contact alert |
| Position and map | GPS, fixed position, basemap, API keys, cache, approximate position |
| Wi-Fi | networks, passwords, Internet check |
| Date and time | automatic or manual time, time zone (automatic from the position) |
| Storage and backups | content of the card, clean-ups, backups, microSD data, reset |
| Screen and lock | theme, backlight, screensaver, sleep, lock, PIN code |
| Keyboard and language | QWERTY / AZERTY / QWERTZ, 12 or 24 h, language packs |
| Diagnostics | battery curve, memory gauges, device, logs |
| Update and about | version, SEARCH for a new one, automatic check |

![Storage](../images/en/storage.png)

**Storage and backups › Content** shows what CORE5 keeps, by kind, and the
free space. **EMPTY** (map cache), **ERASE** (logs) and **KEEP THE LATEST**
(backups) each ask for **CONFIRM**. Permanent maps, the message history and
the settings are never erased from there.

**PIN code** (Screen and lock): 4 to 6 digits, asked at start-up and when
unlocking. After 5 wrong tries, a wait that doubles each time (5 minutes at
most). Forgotten: remove `core5/config/pin.txt` from the microSD on a
computer.

## 10. Your data

Everything CORE5 keeps is in the `core5/` folder of the microSD, or in the
Tab5's own memory when it started without a card:

| Folder or file | Content |
| --- | --- |
| `core5/config/` | settings (`prefs.txt`, `map.txt`), PIN hash, nodes already announced |
| `core5/history/` | message history, one encrypted file per conversation |
| `core5/keys.bin`, `core5/wifi.bin` | API keys and Wi-Fi passwords, encrypted |
| `core5/lang/` | language packs |
| `core5/backup/` | exported settings (never a key, password or channel key) |
| `core5/logs/` | logs written on demand for a bug report |
| `core5/cache/` | map tiles kept while browsing |
| `core5/maps/` | permanent maps you add |
| `core5/battery.txt` | the battery curve |

Encrypted files can only be read by the Tab5 that wrote them. CORE5 never
formats the card.

## 11. Troubleshooting

**The pill says NO MODULE.** Check the Unit C6L is in the Grove port and runs
a MeshCore companion firmware in Grove mode ([web flasher](https://pierre747.github.io/meshcore-m5stack-unit-c6l/)).
CORE5 tries both wirings by itself and keeps the one that answers.

**Nobody receives my messages.** Every node must use the same LoRa settings
(Options › LoRa radio). Advertise (long press for flood), and check the
radio survey for noise.

**No map.** Without Wi-Fi, only tiles already in the cache or on the card
show. The *Offline* quick setting blocks every Internet request.

**The interface stays in English after GET Français.** The language applies
after **RESTART**. If the page says the pack is older than the firmware,
**UPDATE** it.

**Something went wrong.** Record a log: plug the Tab5 into the computer and
run `python3 core5_log.py` (from the package; it needs `pip install
pyserial`). It restarts the Tab5, records 2 minutes and saves the log in
`~/core5-logs/`. Keys and passwords never appear in it. Join that file to
your bug report on [GitHub](https://github.com/Pierre747/Core5/issues).
