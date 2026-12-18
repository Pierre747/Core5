# CORE5 documentation

*[Version française](DOCUMENTATION.fr.md)*

Everything about CORE5, the stand-alone MeshCore terminal for the M5Stack
Tab5: what you need, installation, every screen, your data, troubleshooting,
and building from source. This page describes **CORE5 0.9.36**; what changed
in each version is in the [changelog](CHANGELOG.md).

> [!NOTE]
> CORE5 is in **beta**. It runs every day on a real Tab5 with a Unit C6L;
> 0.9.20 was the first public Release.

> [!TIP]
> Something wrong? [Report a problem](#report-a-problem) in two minutes from
> your browser: only the errors are kept, and you send the report yourself.

## What you need

| Need | What |
| --- | --- |
| **Required** | An **M5Stack Tab5** (ESP32-P4). Its three screens are recognised: ILI9881C + GT911, ST7123 and ST7121 |
| **Required** | **Your MeshCore radio**, either: a **MeshCore companion** (RAK, Heltec, LilyGO, Seeed…) running the **USB companion** firmware on the Tab5's **USB-A port**, or an **M5Stack Unit C6L** on the **Grove port** (companion firmware in Grove mode, 115 200 baud). Tested with MeshCore 1.19 |
| **Required** | A computer with Python 3 and a USB-C **data** cable, to flash |
| Optional | A **microSD** card (FAT32): map tiles, logs, and the reference copy of settings and history. Without one, everything but the map tiles is kept in the Tab5's memory |
| Optional | An **M5Stack GPS v2.1** on the M5-Bus: switches **2 and 7 ON**, all others OFF; fit it with the Tab5 off |
| Optional | A **Wi-Fi** network: map tiles, network time, language packs, update check |

> [!IMPORTANT]
> **No Unit C6L needed.** Most people already have a MeshCore companion:
> flash it with the **USB companion firmware** and plug it into the USB-A
> port ([Prepare a USB companion](#prepare-a-usb-companion)). Boards with
> native USB (nRF52840, ESP32-S3…; checked: Heltec Mesh Node T096) and,
> since 0.9.35, boards with a USB-to-serial chip (CP210x, CH340/CH9102, FTDI;
> on trial). Since 0.9.36, **Bluetooth** companions too (on trial,
> [Pair a Bluetooth companion](#or-pair-a-bluetooth-companion)). Not yet:
> the Prolific PL2303 chip, radios wired by hand. The Tab5 says when the hardware plugged
> in cannot work.

CORE5 is the client: it replaces the phone app, and your radio does the LoRa
work. CORE5 talks to it only through official commands of the MeshCore
companion protocol, so it stays compatible with every MeshCore device and
app.

### Prepare a USB companion

> [!IMPORTANT]
> **A USB companion must go on the Tab5's USB-A port**, whatever it is. The
> USB-C port gives no power and stays for charging, M5Burner and the serial
> log: a companion plugged in there is not seen.

1. Open the [MeshCore flasher](https://flasher.meshcore.io) in Chrome, Edge
   or Opera on a computer, pick your board and the **USB Serial Companion**
   firmware (*companion radio USB*), then flash it. The **Bluetooth**
   companion firmware does not answer over USB; a **repeater** firmware
   neither.
2. Plug the board into the Tab5's **USB-A** port with a data cable (the Tab5
   powers it). The Tab5's USB-C port stays free for the computer and
   `core5_log.py`; a board plugged in there gets no power.
3. That's all: in **AUTOMATIC** (the default), CORE5 finds it. At the first
   start, the set-up assistant shows what answers (step **Your MeshCore
   radio**). Afterwards: Options › **LoRa radio** › **Radio module** ›
   Connection: **AUTOMATIC**, **USB** or **GROVE**; the line below says which
   radio answers, and where.

**Which boards?**
- **Native USB**: nRF52840 (Heltec T096 checked, RAK4631, T-Echo, T114, Xiao
  nRF52…), ESP32-S3/C3/C6 using their own USB, RP2040.
- **USB-to-serial chip** (since 0.9.35, on trial): **CP210x** (Heltec V2/V3,
  older T-Beams…), **CH340/CH341** and **CH9102/CH343** (newer T-Beams…),
  **FTDI**. CORE5 sets the chip to 115 200 baud and leaves its DTR and RTS
  lines idle, so the ESP32 behind it does not restart when the Tab5 opens
  it. The serial log says so: `usb-radio: CP210x chip set to 115200 bauds
  8N1`.

**Hardware not compatible.** The Tab5 says so itself, as a banner (also in
Ne pas déranger; a touch opens Options › LoRa radio) and under Connection,
with the device's USB ID:
- a device that is no serial port (keyboard, memory stick, hub…), after
  3 s;
- a board with a Prolific PL2303 chip, after two tries (7 s);
- a board that does not answer as a MeshCore companion (Bluetooth firmware,
  repeater, another firmware), after five tries (15 s): the message points
  to the MeshCore flasher.

If nothing answers, [send a report](#report-a-problem): the serial log says
what the USB port saw (`usb-radio: …`).

### Or: pair a Bluetooth companion

Since 0.9.36, on trial. Every MeshCore companion running the **Bluetooth
companion firmware** speaks the same language, whatever the board: one
pairing works for all.

1. Flash your companion with the **Bluetooth Companion** firmware
   ([MeshCore flasher](https://flasher.meshcore.io)). It must not be
   connected to a phone at the same time: a companion talks to one app only.
2. Options › **LoRa radio** › **Radio module** › Connection: **BLUETOOTH**
   (or, at the first start, the assistant's step **Your MeshCore radio**).
3. The search (8 s) starts by itself as soon as BLUETOOTH is chosen
   (since 0.9.37); **SEARCH** runs it again. The companions found show with
   their signal: touch yours. If yours is missing but listed under **Other
   devices nearby**, touch it too: CORE5 checks on connecting that it is a
   MeshCore companion.
4. Type its **PIN**: **123456** by default on boards without a screen, or
   the one shown on its screen. The Tab5 pairs, then reconnects by itself at
   every start, without asking the PIN again. **CANCEL** (under the keypad,
   and during the pairing) stops it all; leaving the page does too.

**FORGET** removes the pairing. In **AUTOMATIC**, a paired companion comes
after USB and before the Grove port.

Since 0.9.40: up to **four companions** stay paired; the earlier ones are
listed under "Other companions paired before", one touch switches without
the PIN. The **Bluetooth icon** right of the clock is lavender when the
companion answers, amber otherwise; a banner tells when it is lost, then
back. The **RADIO chip** of the home page changes the mode in one touch.
Options › LoRa radio gives the **radio's battery**.
Since 0.9.41: a touch on the Bluetooth icon opens the RADIO sheet directly,
and the companion's line gives its **signal** (e.g. "signal -61 dBm"); under
-90 dBm, it suggests bringing it closer.

The Tab5's Bluetooth is its ESP32-C6's (the Wi-Fi module): it starts in
about a second once Wi-Fi is up, and only when used. A search asked while
it starts runs as soon as it is ready. **No companion found?** Most often a
phone is still connected to it: a connected companion stops showing. The
serial log says what happens and lists every device seen: `ble-radio: …`.

### Or: prepare the Unit C6L

The easiest way is the
**[web flasher for the Unit C6L](https://pierre747.github.io/meshcore-m5stack-unit-c6l/)**,
in Chrome, Edge or Opera on a computer (not Firefox, Safari or a phone).

1. **Unplug the Grove cable** from the Tab5 first.
2. Connect the Unit C6L to the computer by USB and hold its **Reset** button
   (left side) for 2 seconds to enter download mode.
3. Click **Update firmware** (keeps keys, contacts and settings) or
   **Fresh install / Recovery** (erases everything), then pick the port.
4. On the C6L's little screen: **Settings → Interfaces → Mode → Grove**.
5. Plug the Unit C6L into the Tab5's Grove port.

> [!CAUTION]
> The Grove signals are **3.3 V only**. Never plug the C6L's USB-C while it
> is powered by the Grove cable.

Its own documentation:
[MeshCore for the Unit C6L](https://pierre747.github.io/meshcore-m5stack-unit-c6l/documentation/).

**Two radios at once.** In AUTOMATIC, a radio on the USB-A port wins and
the Grove port is no longer followed. Nothing is damaged, but the radio
left on the Grove port stays on with its own MeshCore identity: its
messages no longer show. Since 0.9.28 the Tab5 asks it every 10 s whether
it is still there (nothing goes on the air; since 0.9.29 only its exact
answer counts, so an empty Grove port never raises the warning) and shows **Two radios plugged
in … Unplug it** as a banner and in Options › LoRa radio › Radio module,
until it is unplugged.

## Install and update

### Install CORE5

> [!IMPORTANT]
> **M5Burner for the first install, Wi-Fi for every update.** M5Burner erases
> the whole memory of the Tab5 before writing CORE5. That is fine the first
> time, but later it would wipe what the Tab5 keeps: Wi-Fi passwords, PIN,
> settings stored without a microSD. Once CORE5 is installed, update it from
> the Tab5 itself, over Wi-Fi ([Update](#update)): everything stays.

#### Option 1 — M5Burner (recommended)

<p align="center">
  <a href="https://burner.m5stack.com/KJ5AVE"><img src="docs/readme/button-burner-en.svg" alt="Install CORE5 with M5Burner" width="440"></a>
</p>

1. Prepare your radio: a MeshCore companion with the **USB companion**
   firmware on the USB-A port ([Prepare a USB companion](#prepare-a-usb-companion)),
   or the **Unit C6L** in **Grove** mode on the Grove port
   ([Or: prepare the Unit C6L](#or-prepare-the-unit-c6l)).
2. Install [M5Burner](https://docs.m5stack.com/en/download) (Windows, macOS,
   Linux) and plug the Tab5 into the computer with a USB-C data cable.
3. Open [CORE5 on M5Burner](https://burner.m5stack.com/KJ5AVE) (or find CORE5 among the Tab5 firmware in
   the app), choose the Tab5's port and touch **Burn**.
4. The Tab5 restarts on CORE5 and its set-up assistant opens. That's it:
   the next versions come over Wi-Fi.

#### Option 2 — Terminal (advanced)

For those who want to keep a copy of the factory firmware first, or to work
offline. These commands write CORE5 without erasing the rest of the memory;
updates are still simpler over Wi-Fi.

1. Download the latest package from
   [Releases](https://github.com/Pierre747/Core5/releases) and unzip it. It
   holds the firmware, `flash_args`, a complete image (`…-complet.bin`), the
   language packs (`lang/`), `core5_log.py` and `SHA256SUMS`.
2. Install esptool once, then find the Tab5's port (plug it in first):

   <!-- os -->
   <details><summary>🪟 Windows · PowerShell</summary>

   ```powershell
   py -m pip install esptool
   [System.IO.Ports.SerialPort]::GetPortNames()   # the Tab5's port, e.g. COM3
   ```

   Python from [python.org](https://www.python.org/downloads/) is needed (tick *Add python.exe to PATH*).

   </details>
   <details><summary>🍎 macOS · Terminal</summary>

   ```sh
   brew install pipx && pipx ensurepath   # Homebrew: https://brew.sh
   pipx install esptool                   # in a new terminal
   ls /dev/cu.usbmodem*                   # the Tab5's port
   ```

   </details>
   <details><summary>🐧 Linux · bash / fish</summary>

   ```sh
   pipx install esptool                   # Arch, CachyOS: sudo pacman -S esptool
   ls /dev/ttyACM*                        # the Tab5's port, usually /dev/ttyACM0
   ```

   If access is refused: `sudo usermod -aG uucp $USER` (`dialout` on Debian and Ubuntu), then log in again.

   </details>
   <!-- /os -->

3. **First time only**, keep a full copy of the factory firmware (16 MB, a
   few minutes). Replace the port with yours:

   <!-- os -->
   <details><summary>🪟 Windows · PowerShell</summary>

   ```powershell
   py -m esptool --chip esp32p4 -p COM3 read-flash 0 0x1000000 tab5-factory.bin
   ```

   </details>
   <details><summary>🍎 macOS · Terminal</summary>

   ```sh
   esptool --chip esp32p4 -p /dev/cu.usbmodem1101 read-flash 0 0x1000000 tab5-factory.bin
   ```

   </details>
   <details><summary>🐧 Linux · bash / fish</summary>

   ```sh
   esptool --chip esp32p4 -p /dev/ttyACM0 read-flash 0 0x1000000 tab5-factory.bin
   ```

   </details>
   <!-- /os -->

4. Check the files, then flash, from the unzipped folder. Every line of the
   check must say **OK**:

   <!-- os -->
   <details><summary>🪟 Windows · PowerShell</summary>

   ```powershell
   cd $HOME\Downloads\core5-tab5-0.9.36   # the unzipped folder
   Get-Content SHA256SUMS | ForEach-Object {
     $hash, $file = $_ -split '\s+', 2
     $file = $file.TrimStart('*')
     if ((Get-FileHash $file -Algorithm SHA256).Hash -eq $hash) { "OK      $file" } else { "FAILED  $file" }
   }
   py -m esptool --chip esp32p4 -p COM3 -b 460800 write-flash "@flash_args"
   ```

   The quotes around `"@flash_args"` are needed: without them PowerShell reads `@` its own way.

   </details>
   <details><summary>🍎 macOS · Terminal</summary>

   ```sh
   cd ~/Downloads/core5-tab5-0.9.36        # the unzipped folder
   shasum -a 256 -c SHA256SUMS
   esptool --chip esp32p4 -p /dev/cu.usbmodem1101 -b 460800 write-flash @flash_args
   ```

   </details>
   <details><summary>🐧 Linux · bash / fish</summary>

   ```sh
   cd ~/Downloads/core5-tab5-0.9.36        # the unzipped folder
   sha256sum -c SHA256SUMS
   esptool --chip esp32p4 -p /dev/ttyACM0 -b 460800 write-flash @flash_args
   ```

   </details>
   <!-- /os -->

> [!TIP]
> If esptool cannot connect: hold **BOOT**, press **RESET**, release
> **BOOT**, and run the command again.

### Update

**Always over Wi-Fi, from the Tab5: it keeps all your settings.** CORE5
checks GitHub Releases 3 seconds after Internet comes (Wi-Fi connected),
then once a day, as you chose in Options › Update and about: **Check for
updates automatically** off, it never checks by itself and shows nothing;
**Offer beta versions too** off, it only tells you about official
versions. Turning one of them on asks GitHub again within seconds. When a new version is out: a banner once, and until it is
installed, on every page, a lit **update icon with a pink dot** beside the
clock and a **pink dot on Options**, also in Ne pas déranger (silently).
Touch the icon or the banner: Options › Update and about opens.
On battery, installing needs at least **20 %** (INSTALL is greyed under it
and says why); with the USB-C cable plugged in, always. There,
tap **INSTALL**, then **CONFIRM**:

1. the Tab5 downloads the new version over Wi-Fi (a bar moves with each
   percent, the text every 5 %; until the restart the screen stays on,
   without screensaver, sleep or lock);
2. it checks its **signature**: only a version signed with the same key as
   the running one is accepted. A damaged, modified or foreign file is
   refused and nothing changes;
3. it restarts on it. The new version starts “on trial”: if it does not
   reach the screens, the Tab5 goes back to the previous one by itself at the
   next start. After 30 s without trouble, it is kept.

The update is written to a second reserved place in memory: the running
version is never erased during the download. Your settings, keys and
history stay. INSTALL is greyed out in *Offline* mode or without Internet.

> [!WARNING]
> **Do not update with M5Burner.** It erases the whole memory first: Wi-Fi
> passwords, PIN and the settings kept in the Tab5 would be lost (what is on
> the microSD stays). Use it only for a first install, or to start again
> from scratch.

> [!IMPORTANT]
> **Moving to 0.9.20: once over USB, with the complete image.** The Tab5's
> memory is reorganised (two places for the program): flash `@flash_args`
> or the `…-complet.bin`, not `core5_tab5.bin` alone. Your settings, keys and
> history stay. After that, later versions install from the Options.

### Go back to the factory firmware

Nothing touches the chip's eFuses:

<!-- os -->
<details><summary>🪟 Windows · PowerShell</summary>

```powershell
py -m esptool --chip esp32p4 -p COM3 write-flash 0 tab5-factory.bin
```

</details>
<details><summary>🍎 macOS · Terminal</summary>

```sh
esptool --chip esp32p4 -p /dev/cu.usbmodem1101 write-flash 0 tab5-factory.bin
```

</details>
<details><summary>🐧 Linux · bash / fish</summary>

```sh
esptool --chip esp32p4 -p /dev/ttyACM0 write-flash 0 tab5-factory.bin
```

</details>
<!-- /os -->

### Safe start

Since 0.9.31 a start that does not finish mends itself, without pulling
the microSD out:

- a start that stops moving for 20 s restarts by itself;
- after **two** starts in a row that did not finish, the settings of the
  last good start come back (the ones that failed stay in
  `core5/config/prefs.bad.txt`), and the **Safe start** banner says so;
- after **four**, the Tab5 goes back to the previous program (the version
  before the last update), once.

A start is good 30 s after the "ready" screen, or as soon as RESTART is
touched in the Options. Switching the Tab5 off twice in a row before those
30 s also counts as two starts that did not finish: the settings of the
last good start then come back, no harm done.

## First start

![Start-up screen](docs/images/en/boot-screen.png)

The **start-up screen** lists each step: screen, storage, speaker, keys,
Wi-Fi module, screens, message history, GPS and LoRa radio. A **green** dot
means done, **amber** means the Tab5 goes on without it (no microSD, no
GPS…), **violet** means under way. The Wi-Fi and the radio keep starting in
the background once Home shows.

**On the very first start**, a **set-up assistant** shows (redone in
0.9.41). Each screen has **SKIP** (on to the next one, nothing sent) and
**SKIP ALL** (the assistant closes); **BACK** goes back:

1. **Language and clock**: English, French or Spanish (built in, no microSD
   or Wi-Fi needed) and the time on **24 H** or **12 H**.
2. **Your MeshCore radio**: AUTOMATIC, USB COMPANION, BLUETOOTH COMPANION
   (searched and paired on the spot) or UNIT C6L (GROVE), with what answers,
   live.
3. **Wi-Fi** (optional): the networks found, strongest first. A secured
   network not remembered asks for its password (the field stays above the
   keyboard; **OTHER NETWORKS** goes back to the list).
4. **Time zone**, only **without Wi-Fi**: AUTOMATIC (follows the position of
   the Tab5) or a zone of the list. With Wi-Fi, the zone follows the
   approximate position and this screen does not show.
5. **Your node**: its name and the radio settings of your region, sent
   together to the radio. They wait for the radio; without it, NEXT goes on
   and Options does it later.
6. **PIN code** (optional).
7. **Ready**: a summary, one line per screen; **touch a line** to go back to
   its screen. **START** closes the assistant; CORE5 restarts only when the
   language changed.

It never comes back, unless the settings are reset (Options › Storage ›
RESET SETTINGS).

![Set-up assistant](docs/images/en/setup.png)

Then, in this order (what the assistant did is already done):

1. **The radio.** The pill at the top right of each page says *MODULE
   CONNECTED* once your radio answers (USB companion or Unit C6L). CORE5 reads its name, its LoRa
   settings, its contacts and its channels.
2. **Your name.** Options › Profile and adverts: the name others see.
3. **The LoRa settings.** Options › LoRa radio › EDIT: pick the MeshCore
   preset used around you, for example *EU/UK (Narrow)*. Every node that
   talks to you must use the same frequency, bandwidth, spreading factor and
   coding rate.
4. **Wi-Fi** (optional). Options › Wi-Fi: pick your network, type the
   password. The time is then set from the network for the Tab5 and the
   radio.
5. **Language** (optional). The interface is in US English; French and
   Spanish are built in. Options › Keyboard and language › Language:
   **Français** or **Español**, then **RESTART**. **UPDATE** fetches a newer
   pack onto the microSD (a pack there wins when it is as recent as the
   firmware's texts or newer).
6. **Advertise.** Contacts › **ADVERTISE** tells the nodes in range that you
   exist (long press: by flood, through the repeaters).

## Getting around

![Home](docs/images/en/home.png)

- The **rail on the left** switches between Home, Messages, Contacts, Map
  and Options.
- The **status bar** shows the clock, Wi-Fi and battery, a crossed bell when
  Do not disturb is on and a crossed cloud when Offline is on.
- Lists scroll with a finger. A **long press** opens more actions (on a
  message, a conversation or a contact).
- A **banner** announces a new message, a new contact or a new version;
  touch it to go there.
- The keyboard has letters, digits, symbols (`?123`, then `#+=`) and emoji.
  Shift twice locks capitals.

**Home** shows the LoRa settings in use (frequency, SF, CR, BW), a **radar**
with the 12 nodes heard most recently at their real bearing (north up) and
distance from your position, and the **network** panel: nodes heard in the
last hour, last signal, unread messages, your last advert and an **ADVERT**
button.

## Messages

![Messages](docs/images/en/messages.png)

Three cards sort the conversations: **CHANNELS**, **DM** (direct messages)
and **ROOMS**. Each shows how many conversations it holds; a **pink badge**
counts the unread messages. **ALL READ** clears them.

**Path on the map** (0.9.41): a long press on a channel message you sent
that a repeater relayed offers **Path on the map**. The map opens on the
route: from your position, in amber, through each repeater with a known
position (numbered, named), the view fitted to it. An unknown repeater keeps
its identifier (e.g. "B7") and counts in the title ("Path: 4 repeater(s), 3
on the map"). The cross **✕** clears the route.

### Channels

Broadcasts, without a delivery receipt. **+ CHANNEL** offers the **Public**
channel (open to all), a **#hashtag channel** (by its name, readable by
whoever knows it), **create a private channel** (a key generated here, to
share by QR code) and **join a private channel** (its name and 32-character
key, or its QR code scanned with the Tab5's camera).

Under a message you sent, CORE5 shows how many times a repeater relayed it.
If none was heard within 30 s, the bubble turns red: **long press ›
RESEND**.

### Direct messages and rooms

Direct messages have a delivery receipt (two ticks). Without one, CORE5
sends again by itself up to 3 times, the last one by flood through the
repeaters, then waits for the contact to be heard and tries again. **Long
press › RESEND** always works.

**Rooms** are room servers that keep the history; CORE5 asks for the
password the first time.

![A conversation](docs/images/en/conversation.png)

- Each conversation keeps its last **200 messages**: 50 shown, **EARLIER
  MESSAGES** at the top loads 50 more. They come back after a restart,
  already read.
- **Long press on a message**: resend it, or delete it from this Tab5 (not
  from the others).
- **Long press on a conversation**: delete its history, or remove the
  channel.
- At most **10 conversations** in all. The counter beside the field shows the
  characters left.

## Contacts

![Contacts](docs/images/en/contacts.png)

- **DISCOVER** looks for the nodes in direct range; **ADVERTISE** announces
  you (long press: flood).
- Three cards: **CLIENTS** (companions and apps), **REPEATERS**, **ROOMS**;
  sensors appear in the list with their own mark.
- **Search** by name or start of key (for example `C005`).
- **MY QR** shows your contact as a QR code; **SCAN** reads someone else's.
- Up to 500 nodes are kept; the list shows 40 at a time.

### A node's sheet

Touch a node to open its sheet.

![A node's sheet with a trace-route](docs/images/en/trace-route.png)

- Signal (RSSI, SNR), hops, last advert, advertised position and distance.
- **ADD TO FAVORITES**: a favorite is never removed by the clean-up of
  inactive contacts.
- **TRACE-ROUTE**: follows the route the radio knows to this node and back,
  with the SNR at each hop. Only repeaters relay a trace.
- **ON THE MAP** (0.9.41, when the route goes through repeaters): the route
  on the map, up to the node itself when it advertises its position.
- **ASK FOR STATUS** (repeater: battery, noise, packets, airtime, uptime) or
  **ASK FOR READINGS** (sensor).
- **ADD TO CONTACTS** for a node heard but not kept by the radio.

## Map

- Without any key, the basemap is **OpenStreetMap dark** (or light). With
  your own key, **CARTO Dark Matter** or **Geoapify**; your own tiles can go
  on the microSD in `core5/maps` ([maps notes](docs/MAPS.md), in French).
- Drag to move, **pinch** to zoom, **+** and **−**, the arrow to come back
  to your position.
- MeshCore nodes show at the position they advertise: disc = client,
  diamond = repeater, square = room, triangle = sensor. Hollow: heard but not
  in your contacts; faded: no news for a day. Touch one for its sheet.
- Your position comes from the **GPS**, a **fixed position** (Options ›
  Position and map), or an **approximate area** from your Internet address
  when there is neither. That area is never sent on the mesh.
- Tiles are kept in a cache on the microSD; Options › Storage and backups ›
  Content shows its size and empties it.

## Options

![Options](docs/images/en/options.png)

At the top, **quick settings** in one touch: Wi-Fi, GPS, Night vision, Do not
disturb and Offline (no Internet request at all). Below, one tile per page:

| Page | What you set there |
| --- | --- |
| Profile and adverts | name, public key, automatic advert, position in adverts |
| LoRa radio | radio module (Grove or USB), MeshCore preset, power, path identifiers, radio survey |
| Contacts | auto-add, clean-up of inactive contacts |
| Notifications | sounds, volume, touch click, Do not disturb (also scheduled), new contact alert |
| Position and map | GPS, fixed position, basemap, API keys, cache, approximate position |
| Wi-Fi | networks, passwords, Internet check |
| Date and time | automatic or manual time, time zone (automatic from the position) |
| Storage and backups | content of the card, clean-ups, backups, microSD data, reset |
| Screen and lock | theme, backlight, **text size**, **animations**, screensaver, sleep, lock, PIN code, emergency wipe |
| Keyboard and language | QWERTY, AZERTY or QWERTZ, 12 or 24 h, language packs |
| Diagnostics | battery curve, memory gauges, device, logs |
| Update and about | version, SEARCH for a new one, automatic check |

![Storage](docs/images/en/storage.png)

**Storage and backups › Content** shows what CORE5 keeps, by kind, and the
free space. **EMPTY** (map cache), **ERASE** (logs) and **KEEP THE LATEST**
(backups) each ask for **CONFIRM**. Permanent maps, the message history and
the settings are never erased from there.

**Text size** (Screen and lock › Display): **NORMAL** or **LARGE**. Large
letters are drawn sharp at their size, not enlarged; the change applies
after a restart (**RESTART**). Before 0.9.34, **LARGE** could freeze the
start (the safe start then put **NORMAL** back): fixed.

**Animations** (Screen and lock › Display, since 0.9.42, on by default):
light effects that never redraw the whole screen, as the Tab5 draws
everything with its processor (a full screen takes about 0.3 s).
- **Start-up**: the screen fades in; the ring around the CORE5 diamond
  fills as the steps finish; Home appears after a short fade to black that
  hides its first drawing.
- **Closing** (update, language, RESTART): a "CORE5 restarts…" screen, then
  a fade to black.
- **Banners** (new message, radio…): they slide down from the top.

The fades are done by the backlight itself: they cost nothing in drawing.
Without animations, everything appears at once, as before.

**PIN code** (Screen and lock): 4 to 6 digits, asked at start-up and when
unlocking. After 5 wrong tries, a wait that doubles each time (5 minutes at
most).

**Emergency wipe** (Screen and lock, under the PIN code): hold **HOLD TO
ERASE EVERYTHING**, then **ERASE** on the « Erase everything? » screen.
See [Your data and privacy](#your-data-and-privacy).

![Diagnostics](docs/images/en/diagnostics.png)

## Your data and privacy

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

- Keys, Wi-Fi passwords and the history are encrypted (AES-256-GCM) with a
  key derived from this Tab5's chip: the card read elsewhere shows nothing.
- The PIN is kept as a salted, stretched hash, never in clear.
- No key, password or position appears in the logs, even partly.
- CORE5 never formats the card.

### Emergency wipe

Options › Screen and lock › **HOLD TO ERASE EVERYTHING** (a long press), then
**ERASE**. In one go, CORE5:

1. removes every contact and repeater **your radio** keeps;
2. erases the message history, the positions heard, the Wi-Fi passwords, the
   map keys, the backups, the logs and the map cache, on the microSD **and**
   in the Tab5's memory;
3. restarts.

The settings, the PIN code, the language packs and the permanent maps stay.
The channels kept by the radio stay too: remove a private channel from
Messages if needed.

![Emergency wipe](docs/images/en/wipe.png)

> [!NOTE]
> The files are deleted, not overwritten. What was encrypted (history, keys,
> Wi-Fi passwords) stays unreadable without this Tab5 anyway; for the rest,
> a recovery tool could still find traces on the microSD.

> [!WARNING]
> The PIN protects the screen, not the card: whoever has both the Tab5 and
> its microSD can read them. Flash encryption and secure boot are not used.
> A forgotten PIN: remove `core5/config/pin.txt` from the card on a computer.

## Report a problem

The fastest way to get a problem fixed: the **report page** records the
Tab5's log in your browser, keeps only what helps, and lets you send it.

<p align="center">
  <a href="https://pierre747.github.io/Core5/report/"><img src="docs/readme/button-report-en.svg" alt="Report a problem" width="440"></a>
</p>

### With the report page (recommended)

1. Plug the Tab5 into a computer with a USB-C **data** cable and open
   [pierre747.github.io/Core5/report](https://pierre747.github.io/Core5/report/)
   (or scan the QR code in Options › Diagnostics, under the logs)
   in **Chrome, Edge or Opera** (they can talk to a USB serial port; Firefox
   and Safari cannot). Close any other program using the port first.
2. Touch **CONNECT** and pick the Tab5 (*USB JTAG/serial debug unit*). Leave
   *Restart the Tab5 first* ticked: its start is part of the report.
3. Do again, on the Tab5, what goes wrong. Then touch **STOP**.
4. Optional: to add the logs of the microSD, while it records, on the Tab5:
   Options › Diagnostics › **WRITE THE LOGS**, then **SEND OVER USB**.
5. Write in a few words what happened, read the report, then **DOWNLOAD THE
   REPORT**, **COPY** it, or **OPEN A GITHUB ISSUE** (prefilled; attach the
   downloaded file if the report was cut).

### What the report keeps, and what it never does

| Kept | Left out or masked |
| --- | --- |
| The firmware version and build, why the Tab5 started, the screen | Every information line: names, networks, positions, messages |
| The warnings and errors, counted, one example of each | Names in quotes (Wi-Fi networks, nodes), IP and MAC addresses |
| A crash report, if there is one | Long hexadecimal strings (keys), `key=` and `password=` values |
| The problem lines of the microSD logs | Pictures (the QR reader's) |

Everything happens in your browser: the page sends nothing by itself, and
you see the report before you send it. CORE5 never writes a key or a
password in its logs anyway.

### Without the page: core5_log.py

The package has the same tool for the terminal. It finds the Tab5 by itself,
restarts it, records 2 minutes (`-s 300` for 5) and saves the log in
`core5-logs` in your home folder, with a summary. To record an update, start
it **before** touching INSTALL.

<!-- os -->
<details><summary>🪟 Windows · PowerShell</summary>

```powershell
py -m pip install pyserial          # once
py core5_log.py -p COM3             # 2 minutes (-s 300 for 5)
py core5_log.py -p COM3 --sd        # then SEND OVER USB on the Tab5
```

</details>
<details><summary>🍎 macOS · Terminal</summary>

```sh
python3 -m venv ~/core5-venv && ~/core5-venv/bin/pip install pyserial   # once
~/core5-venv/bin/python3 core5_log.py -p /dev/cu.usbmodem1101 # 2 minutes (-s 300 for 5)
~/core5-venv/bin/python3 core5_log.py -p /dev/cu.usbmodem1101 --sd # then SEND OVER USB on the Tab5
```

</details>
<details><summary>🐧 Linux · bash / fish</summary>

```sh
sudo pacman -S python-pyserial      # Debian, Ubuntu: sudo apt install python3-serial
python3 core5_log.py                # 2 minutes (-s 300 for 5)
python3 core5_log.py --sd           # then SEND OVER USB on the Tab5
```

</details>
<!-- /os -->

`core5_log.py --sd`, then **SEND OVER USB** on the Tab5, copies the
logs of the microSD (and the QR reader's picture) into
`~/core5-logs/sd_<date>/` without removing the card; a file already received
is not saved again. Once the computer has them, **ERASE THE SENT LOGS** on
the Tab5, then **CONFIRM**, removes exactly the files sent, so the next
report starts clean. Join the files to an
[issue on GitHub](https://github.com/Pierre747/Core5/issues).

## Troubleshooting

**The pill says NO MODULE.** A companion on the USB-A port: it needs the
**USB companion** firmware ([MeshCore flasher](https://flasher.meshcore.io)),
not Bluetooth nor repeater; Options › LoRa radio › Radio module says what the
USB port saw. A Unit C6L: check it is in the Grove port, in Grove mode, with
a MeshCore companion firmware
([web flasher](https://pierre747.github.io/meshcore-m5stack-unit-c6l/));
CORE5 tries both wirings by itself and keeps the one that answers.

**Nobody receives my messages.** Every node must use the same LoRa settings
(Options › LoRa radio). Advertise (long press for flood) and look at the
noise in the radio survey.

**No map.** Without Wi-Fi, only tiles already in the cache or on the card
show. The *Offline* quick setting blocks every Internet request.

**Still in English after GET Français.** The language applies after
**RESTART**. If the page says the pack is older than the firmware, **UPDATE**
it.

**INSTALL refuses the update (signature).** The downloaded file is not
signed with the same key as the running version, or it is damaged: nothing
changed. A Tab5 flashed with a self-built (unsigned) version accepts no update
over Wi-Fi: flash the Release version over USB again.

**The Tab5 went back to the old version.** The new one did not reach the
screens: the Tab5 went back to the previous one, as designed. The serial log
says so (`was refused at start-up`); attach it to a report.

**Something else.** [Report it](#report-a-problem): it takes two minutes and
the report tells what went wrong.

## Known limitations

- The radio: a MeshCore companion with the USB companion firmware on the
  USB-A port (see [Prepare a USB companion](#prepare-a-usb-companion); boards
  with a USB-to-serial chip on trial since 0.9.35), or the Unit C6L on the
  Grove port, or a Bluetooth companion (on trial since 0.9.36); no Prolific
  PL2303 chip yet.
- The emergency wipe deletes files without overwriting them, and keeps the
  radio's channels.
- 0.9.20 is installed over USB (the Tab5's memory is reorganised); later
  versions install from the Options.
- CORE5 never updates the Tab5's ESP32-C6 Wi-Fi module.
- 10 conversations at most (channels, direct messages and rooms together);
  500 nodes; 200 messages per conversation.
- Bluetooth keyboards and mice are not available yet (no driver on the
  Tab5).
- The interface cannot be scaled up; text is sized for the 5-inch screen.
- The serial log shows a version warning from the ESP32-C6 Wi-Fi chip at
  start (`major version mismatch`): expected, the Wi-Fi works with the C6's
  factory firmware, which CORE5 never updates.
- Built for ESP32-P4 chip revisions 1.x (`esptool` prints it); a revision
  3.x chip needs a rebuild (see below).

## For developers

CORE5 is written in C99 with [LVGL](https://lvgl.io). The screens
(`src/ui/`) and the application (`src/app/`) are the same in the desktop
simulator and on the Tab5; only what touches the board lives in
`firmware/main/tab5_*.c`. Rules: [AGENTS.md](AGENTS.md) (French); hardware
limits to check every proposal against:
[CONTRAINTES_TAB5.md](docs/CONTRAINTES_TAB5.md) (French).

### Get the sources

<!-- os -->
<details><summary>🪟 Windows · PowerShell</summary>

```powershell
git clone --recursive https://github.com/Pierre747/Core5.git
cd Core5; git checkout dev/core5
```

</details>
<details><summary>🍎 macOS · Terminal</summary>

```sh
git clone --recursive https://github.com/Pierre747/Core5.git
cd Core5 && git checkout dev/core5
```

</details>
<details><summary>🐧 Linux · bash / fish</summary>

```sh
git clone --recursive https://github.com/Pierre747/Core5.git
cd Core5 && git checkout dev/core5
```

</details>
<!-- /os -->

The `lvgl/` and `FreeRTOS/` submodules must be at their recorded revisions
(`git submodule update --init --recursive`). The generated fonts are in the
repository.

### The simulator

Needs a C compiler, CMake, make or Ninja, and SDL2 with its headers.
Validated on CachyOS Linux.

<!-- os -->
<details><summary>🪟 Windows · PowerShell</summary>

```powershell
wsl --install -d Ubuntu     # once, then restart Windows
wsl                         # then, inside Ubuntu, the Linux tab's commands
```

The simulator needs Linux tools: on Windows it runs in WSL (Linux inside Windows), with the Linux tab's commands (Debian, Ubuntu).

</details>
<details><summary>🍎 macOS · Terminal</summary>

```sh
brew install cmake sdl2
cmake -S . -B build
cmake --build build -j 4
ctest --test-dir build --output-on-failure
./bin/main
```

Not tried on macOS yet: tell us if something gets stuck.

</details>
<details><summary>🐧 Linux · bash / fish</summary>

```sh
sudo pacman -S --needed base-devel cmake sdl2    # Debian, Ubuntu: sudo apt install build-essential cmake libsdl2-dev
cmake -S . -B build
cmake --build build -j 4
ctest --test-dir build --output-on-failure
./bin/main
```

</details>
<!-- /os -->

In VS Code: open `simulator.code-workspace`, pick **Debug LVGL demo with
gdb**, press **F5**. The logical resolution is always 1280 × 720;
`MESHCORE_SIMULATOR_ZOOM=0.75 ./bin/main` gives a smaller window and
`MESHCORE_SIMULATOR_SIZE=320x480 ./bin/main` the compact layout.

<details>
<summary>Mouse and keyboard in the simulator</summary>

- **Wheel** (or two fingers on a touchpad) scrolls the area under the
  pointer; over the map it zooms. Shift + wheel scrolls sideways.
- **Left-button drag** scrolls like a finger; the scrollbar can be grabbed.
- **Escape** closes the topmost sheet, menu or editor; a click outside too.
- The computer keyboard types into the open field, with Ctrl+V / C / X / A
  and the system clipboard. Sensitive fields are masked, with an eye.
- **F2** and **F3**: lost acknowledgements and demo QR code.
- `MESHCORE_MAP_DEBUG=1 ./bin/main` traces every map step, never a key.

The simulator uses made-up mesh data; the Tab5 never does.
</details>

### Tests

About sixty tests: model and companion protocol, history, storage, maps,
every screen at 1280 × 720 and 320 × 480. AddressSanitizer and
UndefinedBehaviorSanitizer run in a separate build directory:

<!-- os -->
<details><summary>🪟 Windows · PowerShell</summary>

```powershell
wsl    # then, inside Ubuntu, the Linux tab's commands
```

</details>
<details><summary>🍎 macOS · Terminal</summary>

```sh
cmake -S . -B build/sanitizers -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DLV_BUILD_CONF_PATH=tests/lv_conf_sanitizers.h \
  '-DCMAKE_C_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' \
  '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' \
  '-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined'
cmake --build build/sanitizers -j 4
ctest --test-dir build/sanitizers --output-on-failure
```

</details>
<details><summary>🐧 Linux · bash / fish</summary>

```sh
cmake -S . -B build/sanitizers -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DLV_BUILD_CONF_PATH=tests/lv_conf_sanitizers.h \
  '-DCMAKE_C_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' \
  '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' \
  '-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined'
cmake --build build/sanitizers -j 4
ctest --test-dir build/sanitizers --output-on-failure
```

</details>
<!-- /os -->

`build/tests/capture_vector_v3 <folder>` saves every screen (French;
`CORE5_TEST_LANG=en` for English): the images of this page come from there.

### The firmware

ESP-IDF **v5.5.6**:

<!-- os -->
<details><summary>🪟 Windows · PowerShell</summary>

```powershell
mkdir $HOME\esp; cd $HOME\esp
git clone -b v5.5.6 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf; .\install.ps1 esp32p4
. $HOME\esp\esp-idf\export.ps1      # in every new PowerShell
```

Git and Python are needed; otherwise Espressif's installer (ESP-IDF Installation Manager) does it all, version 5.5.6.

</details>
<details><summary>🍎 macOS · Terminal</summary>

```sh
brew install cmake ninja dfu-util ccache python3
mkdir -p ~/esp && cd ~/esp
git clone -b v5.5.6 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf && ./install.sh esp32p4
. ~/esp/esp-idf/export.sh          # in every new terminal
```

</details>
<details><summary>🐧 Linux · bash / fish</summary>

```sh
sudo pacman -S --needed git wget flex bison gperf python cmake ninja ccache dfu-util libusb
mkdir -p ~/esp && cd ~/esp
git clone -b v5.5.6 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf && ./install.sh esp32p4
. ~/esp/esp-idf/export.sh          # in every new terminal (export.fish with Fish)
```

Debian, Ubuntu: `sudo apt install git wget flex bison gperf python3 python3-venv cmake ninja-build ccache libffi-dev libssl-dev dfu-util libusb-1.0-0`.

</details>
<!-- /os -->

Build and flash:

<!-- os -->
<details><summary>🪟 Windows · PowerShell</summary>

```powershell
cd firmware
idf.py set-target esp32p4          # the first time only
idf.py build
idf.py -p COM3 flash monitor
```

</details>
<details><summary>🍎 macOS · Terminal</summary>

```sh
cd firmware
idf.py set-target esp32p4          # the first time only
idf.py build
idf.py -p /dev/cu.usbmodem1101 flash monitor
```

</details>
<details><summary>🐧 Linux · bash / fish</summary>

```sh
cd firmware
idf.py set-target esp32p4          # the first time only
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

</details>
<!-- /os -->

The first build downloads the screen, touch and Wi-Fi drivers; offline, see
“Construction hors ligne” in [FIRMWARE_TAB5.md](docs/FIRMWARE_TAB5.md). For a
revision 3.x chip, set `CONFIG_ESP32P4_SELECTS_REV_LESS_V3=n` in
`firmware/sdkconfig.defaults`, delete `firmware/sdkconfig` and build again.

A release package holds `bootloader/bootloader.bin`,
`partition_table/partition-table.bin`, `ota_data_initial.bin`,
`core5_tab5.bin`, `flash_args`, the complete image (`esptool --chip esp32p4
merge-bin -o core5-complet.bin @flash_args`), `lang/*.lang`,
`tools/core5_log.py` and their `SHA256SUMS`. The version printed at start is
the Git commit: build after committing.

**Signing (0.9.20).** The build outputs an **unsigned** program
(`CONFIG_SECURE_BOOT_BUILD_SIGNED_BINARIES=n`): the RSA-3072 private key stays
on the publisher's computer, never in the repository nor on the build
machine. `scripts/signer.fish` signs the program with `espsecure sign-data
--version 2`, checks the signature and rebuilds the complete image. No eFuse
is touched (no hardware secure boot): the Tab5 accepts an update signed with
the same key as the running program. An unsigned program works, but refuses
every update over Wi-Fi. Partition table: `firmware/partitions.csv` (two
6 MB places, `ota_0` and `ota_1`, automatic return to the previous one if the
new one does not reach the screens).

### Languages and fonts

Every text of the code is in US English, through `_("…")` (or `N_("…")` in
a table). A pack, `lang/<code>.lang`, has a header (`@code`, `@name`,
`@decimal`, `@date`, `@version`) and `msgid` / `msgstr` pairs; the printf
conversions must stay the same, in the same order. `python3
tools/i18n/check.py` lists what each pack misses. When a version adds texts,
raise `MESHCORE_CORE5_TEXTS_VERSION` in `src/app/meshcore_version.h`.

Fonts are chosen in `src/ui/meshcore_typography.c` only; `src/ui/fonts/` is
generated by `tools/fonts/generate.py`, never edited by hand
([sources and licences](assets/fonts/README.md)).

### This documentation

`DOCUMENTATION.md` and `DOCUMENTATION.fr.md` are the source: keep both
languages with the same sections in the same order.
`python3 scripts/build_docs_page.py` turns them into the site
(`site/documentation/`), with its light and dark themes; the Pages workflow
does it on every push to `main`.

## Contributing

- Branch from `dev/core5`; `main` is never changed directly.
- One change at a time, with its tests, no new warning, tests passing in both
  builds.
- Note the change in [CHANGELOG.md](CHANGELOG.md) and
  [CHANGELOG.fr.md](CHANGELOG.fr.md), and update this documentation in both
  languages.
- Everything stays compatible with the MeshCore companion protocol.
- No key, password or position in the logs, even partly.

## Credits and licence

- Original CORE5 code: **MIT** ([LICENSE](LICENSE)). Copyright 2026 is
  collectively attributed to “MeshCore T5 contributors”; this does not claim
  that a legal organization exists.
- The simulator port comes from
  [lvgl/lv_port_pc_vscode](https://github.com/lvgl/lv_port_pc_vscode) and
  keeps its [MIT notice](licence.txt).
- LVGL, FreeRTOS, ESP-IDF, SDL and the other third-party components keep
  their own licences. The Oxanium and Rajdhani **TTFs and the C font
  resources generated from them** stay under the **SIL Open Font License
  1.1** and are not relicensed under MIT
  ([THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).
- [MeshCore](https://github.com/meshcore-dev/MeshCore), the open LoRa mesh
  CORE5 speaks to. Map data © OpenStreetMap contributors; CARTO and Geoapify
  tiles under their own terms.
- The documentation site's style comes from the
  [MeshCore C6L web flasher](https://pierre747.github.io/meshcore-m5stack-unit-c6l/),
  icons by [Lucide](https://lucide.dev) (ISC).

<sub>Independent community project, not affiliated with MeshCore, M5Stack or
Espressif.</sub>
