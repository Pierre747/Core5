# CORE5 documentation

*[Version française](DOCUMENTATION.fr.md)*

Everything about CORE5, the stand-alone MeshCore terminal for the M5Stack
Tab5: what you need, your radio, installing, each screen, your data,
troubleshooting and building from source. This page describes **CORE5
1.3.0**, the stable version; what changed in each version is in the
[changelog](CHANGELOG.md). Button names are those of the English interface.

> [!IMPORTANT]
> **CORE5 is open to every MeshCore companion.** It is no longer tied to the
> Unit C6L: a RAK, Heltec, LilyGO, Seeed… companion works as it is, plugged in
> by **USB** or paired over **Bluetooth**. The Unit C6L stays a very good
> choice, on the Grove port.

> [!TIP]
> Something wrong? [Report it](#report-a-problem) in two minutes from your
> browser: only the errors are kept, and you are the one who sends the report.

<p align="center">
  <img src="docs/images/en/tour.webp" alt="CORE5 starting, then Home, the radio, messages, contacts, the map and the Options" width="860">
</p>

## What you need

| Need | What |
| --- | --- |
| **Required** | An **M5Stack Tab5** (ESP32-P4). Its three screens are recognised: ILI9881C + GT911, ST7123 and ST7121 |
| **Required** | **A MeshCore radio**, your choice: a **MeshCore companion** (RAK, Heltec, LilyGO, Seeed…) by **USB** or over **Bluetooth**, or an **M5Stack Unit C6L** on the Grove port. Tried with MeshCore 1.19 |
| **Required** | A computer and a **data** USB-C cable, for the first install |
| Optional | A **microSD** card (FAT32): map tiles, logs, and the reference copy of the settings and history. Without a card, everything is kept in the Tab5's memory, with a small offline map ([With or without a microSD](#with-or-without-a-microsd)) |
| Optional | An **M5Stack GPS**: the GPS module V2 on the M5-Bus ([settings](#the-m5stack-gps-module-v2)), or [another M5Stack GPS](#other-m5stack-gps-from-0951), on the M5-Bus or the Grove port |
| Optional | A **Wi-Fi** network: map tiles, network time, language packs, updates |

CORE5 is the client: it replaces the phone app, and your radio does the LoRa
work. It only talks to it with the official commands of the MeshCore companion
protocol: it stays compatible with every MeshCore device and app.

## Hardware tried with CORE5

CORE5 runs every day on a Tab5 with this hardware: it is the hardware you can
buy without a second thought.

### The Unit C6L

<p align="center"><img src="docs/images/hardware/unit-c6l.webp" alt="M5Stack Unit C6L with its LoRa and Wi-Fi antennas" width="260"></p>

The **M5Stack Unit C6L** is a LoRa radio (SX1262) driven by an ESP32-C6, at
**868 MHz** (Europe) or **922 MHz** depending on the model. It plugs into the
Tab5's **Grove port** with its cable, and the Tab5 powers it. It can also be
a **Bluetooth** companion. See [Or: the Unit C6L](#or-the-unit-c6l) to get it
ready.

### The M5Stack GPS module V2

<p align="center"><img src="docs/images/hardware/gps-v2.webp" alt="M5Stack GPS module V2, ATGM336H-6N chip, seen from below with its switches" width="300"></p>

The **M5Stack GPS module V2** (**ATGM336H-6N** chip) mounts at the back of the
Tab5, on the **M5-Bus**. For it to talk to the Tab5:

| Setting | Value |
| --- | --- |
| Switches **2 and 7** | **ON** |
| Every other switch | OFF |
| Serial link | the Tab5 receives on **G7** and sends on **G6**, at **115,200 baud** |
| Power | **5 V** from the M5-Bus, switched on by CORE5 at start-up |
| Left free | GPIO 37 and 38; on the Grove A port CORE5 only listens (for a Unit GPS), sending nothing |

> [!WARNING]
> Mount or remove the module **with the Tab5 off**. A switch in the wrong
> position breaks nothing, but the GPS does not answer: the start-up screen
> then shows the GPS in amber.

At start-up, the serial log says `tab5-gps: listening: M5-Bus (RX G7, TX G6)
and Grove port (RX G54)…` then `GPS found on the M5-Bus at 115200 bauds`.
Options › **Position and map** gives the number of satellites.

### Other M5Stack GPS (from 0.9.51)

CORE5 reads standard **NMEA 0183**, whoever made the chip. At start-up it
**finds by itself** where and how fast the GPS talks: on the **M5-Bus** at
the back, then on the **Grove port**, at **115,200**, **38,400** then **9,600
baud**, about 2.5 seconds per try. It keeps the first one that sends valid
sentences and says so in the serial log (`GPS found on the Grove port at 9600
bauds`, for instance). If the GPS goes quiet for more than 10 seconds, the
search starts again. Nothing to set in CORE5, and **no microSD card needed**.

| M5Stack GPS | Where to plug it | Stock speed |
| --- | --- | --- |
| **Module GPS v2.0 / v2.1** (AT6668) | M5-Bus, switches 2 and 7 ON | 115,200 baud |
| **Module GNSS M135** (u-blox NEO-M9N) | M5-Bus | 38,400 baud |
| **Module GPS M003**, **COMX GPS** (u-blox NEO-M8N) | M5-Bus | 9,600 baud |
| **Unit GPS v1.1**, **Unit GPS SMA** (AT6668) | Grove port, with its cable | 115,200 baud |
| **Unit GPS** (AT6558) | Grove port, with its cable | found by itself |

For an M5-Bus module other than the GPS v2, set its switches so that its **TX
output reaches M5-Bus pin 15** and its **RX input pin 16**: those are G7 and
G6 on the Tab5. Switch numbers differ from one module to the next: follow the
module's silkscreen. Plug in **one GPS at a time**: CORE5 keeps the first one
it hears.

**A Unit GPS on the Grove port: version 0.9.53 or later.** An M5Stack Unit
GPS sends its sentences on the **white wire** (G54) of its cable. Versions
0.9.51 and 0.9.52 listened on the yellow wire and never heard it: update
before trying. The Grove port does **one thing at a time**:

- radio on **USB COMPANION** or **BLUETOOTH**: CORE5 leaves the Grove port to
  the GPS and sends nothing on it;
- radio on **AUTOMATIC**: a GPS found on the Grove port keeps the port, and the
  radio waits for a USB or Bluetooth companion;
- radio on **GROVE** (a Unit C6L): the port belongs to the radio, no Unit GPS
  at the same time; use an M5-Bus GPS instead.

> [!NOTE]
> Only the GPS v2 module has been tried on the Tab5. The others follow
> M5Stack's sheets (speed, pins): if one of them is not found, send the
> serial log.

### The BT-104D GNSS antenna (optional)

<p align="center"><img src="docs/images/hardware/gnss-antenna.webp" alt="BT-104D spiral GNSS antenna" width="220"></p>

The GPS module **comes with its own antenna**, which works very well and plugs
in directly, **with no adapter**: you need nothing else to get your position.
The **BT-104D** antenna is an **optional extra**, sold separately, which
replaces the stock antenna on the module's SMA socket; **only it needs the
adapter** described below, without which it does not work. It is an **active
spiral** antenna (gain 28 dB ± 2) for the L1 band of every system: **GPS L1,
GLONASS G1, BeiDou B1 and Galileo E1**. It measures 18.5 × 50 mm.

**Why the BT-104D? A comfort choice, not a necessity.** The antenna supplied
with the M5Stack GPS v2 module is a flat antenna at the end of a **one-metre
cable**. It receives very well, but that cable hangs behind the Tab5 as soon as
you move around. The BT-104D screws straight onto the module: no more cable,
the Tab5 stays compact and is stowed in one piece. It therefore mostly suits
**on-the-go use** (on foot, hiking, out in the field). For use at a fixed spot,
or if the cable does not bother you, keep the stock antenna: there is nothing
to buy.

<p align="center"><img src="docs/images/hardware/sma-adapter.webp" alt="Straight SMA male to SMA female adapter raising the antenna" width="260"></p>
<p align="center"><sub>A single adapter, shown from two angles: on the left the nut side (SMA male, with a <b>pin</b> in the middle), which screws onto the GPS module; on the right the threaded side (SMA female, with a <b>hole</b> in the middle), which takes the antenna.</sub></p>

> [!WARNING]
> **If you take the BT-104D, order the adapter too: without it, the BT-104D
> cannot be used.** Screwed straight onto the GPS module's socket, the BT-104D's base
> touches the case: the case no longer goes back cleanly on the back of the
> Tab5. You need a **straight SMA male to SMA female adapter**, which raises
> it just enough. Take care not to pick an **RP-SMA** one: it screws on too,
> but makes no contact.
>
> The adapter used for CORE5 is ordered separately, from **BEVOTOP RF Series
> Store** on AliExpress ([its listing](https://www.aliexpress.com/item/1005006678793408.html), "Adaptateur droit SMA/RP SMA mâle
> vers RP SMA femelle… 2 pièces/lot", straight SMA/RP-SMA adapter, 2 pieces
> per lot),
> **model no. 4** (badge at the top left of the picture), colour **"SMA M to
> SMA F"**. The lot of two costs about €1.

Screw the adapter onto the GPS module's socket (nut side, SMA male), then
the antenna onto the adapter (threaded side, SMA female). It changes nothing to the signal nor to the
settings.

<p align="center"><img src="docs/images/hardware/gnss-antenna-mounted.webp" alt="The BT-104D on the Tab5's GPS module with its SMA adapter" width="360"></p>

## Your MeshCore radio

Three ways to link your radio to the Tab5. In **AUTOMATIC** (the default),
CORE5 takes USB, then the paired Bluetooth companion, then the Grove port. You
choose in the welcome assistant, in one gesture from Home's **RADIO** chip, or
in Options › **LoRa radio** › **Radio module**.

![The RADIO window, opened from Home](docs/images/en/radio-sheet.webp)

### A USB companion

> [!IMPORTANT]
> **A USB companion always goes on the Tab5's USB-A port.** The USB-C port
> gives no power and is kept for charging, M5Burner and the serial log: a
> companion plugged in there is not seen.

1. Open the [MeshCore flasher](https://flasher.meshcore.io) in Chrome, Edge
   or Opera on a computer, choose your board and the **USB Serial Companion**
   firmware, then flash.
2. Plug the board into the Tab5's **USB-A** port with a data cable. The Tab5
   powers it.
3. That's it: in AUTOMATIC or **USB COMPANION**, CORE5 finds it and reads its
   name, LoRa settings, contacts and channels.

> [!WARNING]
> **Use a plain USB data cable: no cable with an LED, no charge-only cable.**
> A light-up cable adds a small circuit on the line, or has data wires that
> are too weak: the board is seen, but the link keeps breaking (the log says
> `USB transfer failed (status 1), N so far`, and the radio stays on
> "connecting…"). A charge-only cable has no data wires: nothing is seen. The
> cable that came with the board, or any ordinary data cable, short or long,
> does the job.
>
> **An LED cable also jams the radio** (lesson learned, issue #9). On the
> Tab5's USB-A port, the small circuit of an LED cable (charge light, power
> display) can radiate a comb of lines up to 868 MHz, right next to the
> companion's antenna: the radio hardly hears the mesh any more (one message
> in two days). The same cable on a computer was fine; swapped for a plain
> cable, everything was quiet.

**Which boards?**
- **Native USB**: nRF52840 (Heltec Mesh Node T096 checked, RAK4631, T-Echo,
  T114, Xiao nRF52…), ESP32-S3/C3/C6 using their own USB (Seeed Xiao
  ESP32-S3 + Wio-SX1262 checked by a user), RP2040.
- **USB-to-serial chip**: CP210x (Heltec V2/V3, older T-Beams…),
  CH340/CH341, CH9102/CH343 (recent T-Beams…) and FTDI. CORE5 sets the chip to
  115,200 baud and leaves its DTR and RTS lines idle, so the ESP32 behind it
  does not restart. Not checked on a real board yet: tell us if it works.

**Hardware that cannot work.** The Tab5 says so itself, in a banner and under
Connection, with the device's USB IDs: a device that is not a serial port (keyboard,
USB stick, hub), a Prolific PL2303 chip, or a board that does not answer as a
MeshCore companion (Bluetooth firmware, repeater…). The message then points to
the MeshCore flasher.

### Or: a Bluetooth companion

Every MeshCore companion with the **Bluetooth firmware** speaks the same
language, whatever the board: one pairing works for all of them.

<p align="center"><img src="docs/images/en/bluetooth.webp" alt="Pairing a Bluetooth companion: BLUETOOTH COMPANION, the search, the companion touched, its PIN, then connected" width="720"></p>

1. Flash your companion with the **Bluetooth Companion** firmware
   ([MeshCore flasher](https://flasher.meshcore.io)). It must not be connected
   to a phone at the same time: a companion talks to one app only, and hides
   once connected.
2. Touch Home's **RADIO** chip (or Options › LoRa radio › Radio module), then
   **BLUETOOTH COMPANION**. The search (8 s) starts by itself; **SEARCH**
   starts it again.
3. Touch your companion in the list. If it is not there but shows under
   **Other devices nearby**, touch it too: CORE5 checks on connecting that it
   really is a MeshCore companion.
4. Type its six-digit **PIN**: **123456** by default on boards without a
   screen, or the one on its screen, then **OK**. **CANCEL** stops everything.

The Tab5 then reconnects by itself at every start, without asking the PIN
again. Up to **four companions** stay paired: the earlier ones are listed
below, one touch switches between them without a PIN. **FORGET** removes the
one in use.

While Bluetooth is in use:
- the **Bluetooth icon** right of the clock is lavender when the companion
  answers, amber while connecting or after a loss; a touch opens the RADIO
  window;
- a **banner** says when the companion is lost, then back;
- Options › LoRa radio gives its **signal** ("signal -61 dBm", with a tip
  under -90 dBm) and the **radio's battery**.

The Tab5's Bluetooth is the one of its ESP32-C6 (the Wi-Fi module): it starts
in about a second, and only when it is used. CORE5 never changes the ESP32-C6's
firmware.

### Or: the Unit C6L

The easiest way is the
**[web flasher for the Unit C6L](https://pierre747.github.io/meshcore-m5stack-unit-c6l/)**,
in Chrome, Edge or Opera on a computer (not Firefox, Safari or a phone).

1. **Unplug the Grove cable** from the Tab5 first.
2. Plug the Unit C6L into the computer by USB and hold its **Reset** button
   (left side) for 2 seconds to enter download mode.
3. Click **Update firmware** (keeps keys, contacts and settings) or **Fresh
   install / Recovery** (erases everything), then choose the port.
4. On the C6L's small screen: **Settings → Interfaces → Mode → Grove**.
5. Plug the Unit C6L into the Tab5's Grove port.

> [!CAUTION]
> The Grove signals are **3.3 V only**. Never plug in the C6L's USB-C while
> the Grove cable powers it.

Its own documentation:
[MeshCore for the Unit C6L](https://pierre747.github.io/meshcore-m5stack-unit-c6l/documentation/).

### Two radios at once

In AUTOMATIC, a USB radio wins over the Grove port. Nothing gets damaged, but
the radio left on the Grove port keeps its own MeshCore identity: its messages
no longer show. Every 10 s the Tab5 asks it whether it is still there (nothing
goes on air) and shows **Two radios plugged in … Unplug it** in a banner and
in Options › LoRa radio, until it is unplugged.

## Install and update

### Install CORE5

> [!IMPORTANT]
> **M5Burner for the first install, Wi-Fi for every update.** M5Burner erases
> the Tab5's whole memory before writing CORE5. Fine the first time, but later
> it would wipe what the Tab5 keeps: Wi-Fi passwords, PIN code, settings saved
> without a microSD. Once CORE5 is installed, update it from the Tab5, over
> Wi-Fi ([Update](#update)): everything is kept.

#### Option 1 — M5Burner (recommended)

<p align="center">
  <a href="https://burner.m5stack.com/JJ82DR"><img src="docs/readme/button-burner-en.svg" alt="Install CORE5 with M5Burner" width="440"></a>
</p>

1. Get your radio ready ([Your MeshCore radio](#your-meshcore-radio)).
2. Install [M5Burner](https://docs.m5stack.com/en/download) (Windows, macOS,
   Linux) and plug the Tab5 into the computer with a data USB-C cable.
3. Open [CORE5 on M5Burner](https://burner.m5stack.com/JJ82DR) (or look for
   CORE5 among the Tab5 firmwares in the app), choose the Tab5's port and
   press **Burn**.
4. The Tab5 restarts on CORE5 and its welcome assistant opens. Done: the next
   versions come over Wi-Fi.

#### Option 2 — Terminal (advanced)

To keep a copy of the factory firmware first, or to work offline. These
commands write CORE5 without erasing the rest of the memory.

1. Download the latest package from the
   [Releases](https://github.com/Pierre747/Core5/releases/latest) and unzip
   it. It holds the firmware, `flash_args`, a full image (`…-complet.bin`),
   the language packs (`lang/`), `core5_log.py` and `SHA256SUMS`.
2. Install esptool once, then find the Tab5's port (plug it in first):

   <!-- os -->
   <details><summary>🪟 Windows · PowerShell</summary>

   ```powershell
   py -m pip install esptool
   [System.IO.Ports.SerialPort]::GetPortNames()   # the Tab5's port, e.g. COM3
   ```

   You need Python from [python.org](https://www.python.org/downloads/) (tick *Add python.exe to PATH*).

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
   ls /dev/ttyACM*                        # the Tab5's port, often /dev/ttyACM0
   ```

   If access is denied: `sudo usermod -aG uucp $USER` (`dialout` on Debian and Ubuntu), then log in again.

   </details>
   <!-- /os -->

3. **The first time only**, keep a full copy of the factory firmware (16 MB,
   a few minutes). Replace the port with yours:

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

4. Check the files, then flash, from the unzipped folder. Each line of the
   check must say **OK**:

   <!-- os -->
   <details><summary>🪟 Windows · PowerShell</summary>

   ```powershell
   cd $HOME\Downloads\core5-tab5-1.3.0   # the unzipped folder
   Get-Content SHA256SUMS | ForEach-Object {
     $hash, $file = $_ -split '\s+', 2
     $file = $file.TrimStart('*')
     if ((Get-FileHash $file -Algorithm SHA256).Hash -eq $hash) { "OK      $file" } else { "FAILED  $file" }
   }
   py -m esptool --chip esp32p4 -p COM3 -b 460800 write-flash "@flash_args"
   ```

   The quotes around `"@flash_args"` are needed: without them, PowerShell reads `@` its own way.

   </details>
   <details><summary>🍎 macOS · Terminal</summary>

   ```sh
   cd ~/Downloads/core5-tab5-1.3.0        # the unzipped folder
   shasum -a 256 -c SHA256SUMS
   esptool --chip esp32p4 -p /dev/cu.usbmodem1101 -b 460800 write-flash @flash_args
   ```

   </details>
   <details><summary>🐧 Linux · bash / fish</summary>

   ```sh
   cd ~/Downloads/core5-tab5-1.3.0        # the unzipped folder
   sha256sum -c SHA256SUMS
   esptool --chip esp32p4 -p /dev/ttyACM0 -b 460800 write-flash @flash_args
   ```

   </details>
   <!-- /os -->

> [!TIP]
> If esptool does not connect: hold **BOOT**, press **RESET**, release
> **BOOT**, then run the command again.

### Update

**Always over Wi-Fi, from the Tab5: all your settings are kept.**

![Options › Update and about](docs/images/en/options-update.webp)

CORE5 asks the GitHub Releases 3 seconds after Internet arrives, then once a
day, as you chose in Options › **Update and about**: **Check for updates
automatically**, and **Offer beta versions too** (off: only stable versions
are offered). When a new version is out: a banner, and until it is installed,
an **update icon with a pink dot** next to the clock and a **pink dot on
Options**. A touch opens the page.

Since 1.1.6, **SEARCH** and **INSTALL** sit side by side to the right of the
version, large enough for a finger; the two switches are further down, after a
line, so they are not touched by mistake. No microSD needed.

Press **INSTALL**, then **CONFIRM**:

1. the Tab5 downloads the new version over Wi-Fi (the screen stays on until
   the restart);
2. it checks its **signature**: only a version signed with the same key as
   the running one is accepted. A damaged, modified or foreign file is
   refused and nothing changes;
3. it restarts on it, with a short fade to black. The new version starts "on
   trial": if it does not reach the screens, the Tab5 goes back to the
   previous one by itself. After 30 s without trouble, it is kept.

The update is written into a second reserved place in the memory: the running
version is never erased while downloading. On battery, at least **20 %** is
needed to install (INSTALL says so); with the USB-C cable, always.

> [!WARNING]
> **Do not update with M5Burner.** It erases the whole memory first: Wi-Fi
> passwords, PIN code and the settings kept in the Tab5 would be lost (what is
> on the microSD stays). Keep it for a first install, or to start from scratch.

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

A start that does not finish repairs itself, without taking the microSD out:

- a start that no longer moves for 20 s restarts by itself;
- after **two** failed starts in a row, the settings of the last good start
  come back (the failed ones stay in `core5/config/prefs.bad.txt`), and the
  **Safe start** banner says so;
- after **four**, the Tab5 goes back to the previous program, once.

A start is good 30 s after the "ready" screen, or as soon as RESTART is
pressed in the Options.

## First start

<p align="center"><img src="docs/images/en/start.webp" alt="The start: the screen lights up, the ring fills, Home appears; then the closing and its fade to black" width="760"></p>

The **start-up screen** lists each step: screen, storage, speaker, keys, Wi-Fi
module, screens, message history, GPS and LoRa radio. A **green** dot: done;
**amber**: the Tab5 goes on without it (no microSD, no GPS…); **violet**:
running. The ring around the CORE5 diamond fills as the steps go. The Wi-Fi
and the radio finish starting in the background once Home is shown.

### The welcome assistant

At the very first start, an **assistant** appears. Each screen has **SKIP**
(nothing is sent) and **SKIP ALL** (the assistant closes); **BACK** goes
back.

<p align="center"><img src="docs/images/en/setup.webp" alt="The welcome assistant, screen by screen" width="760"></p>

1. **Language and clock**: English, French, Spanish, German or Chinese
   (built in, no microSD or Wi-Fi needed; German and Chinese since 1.0.7) and
   the time in **24 H** or **12 H**.
2. **Your MeshCore radio**: AUTOMATIC, USB COMPANION, BLUETOOTH COMPANION
   (search and PIN right there) or UNIT C6L (GROVE), with what answers, live.
3. **Wi-Fi** (optional): the networks found, strongest first; the password
   stays above the keyboard.
4. **Time zone**, only **without Wi-Fi**: with Wi-Fi, it follows the
   approximate position.
5. **Your node**: its name and the radio settings of your region (for example
   *EU/UK (Narrow)*), sent to the radio together.
6. **PIN code** (optional).
7. **Ready**: a summary, one line per screen; **touch a line** to go back to
   it. **START** closes the assistant; CORE5 only restarts if the language
   changed.

![Ready: the summary](docs/images/en/setup-6.webp)

The assistant does not come back, unless the settings are reset (Options ›
Storage and backups › RESET SETTINGS). Everything it sets is in the Options
too.

Then **announce yourself**: Contacts › **ADVERTISE** tells the nodes in range
you are there (long press: flood, through the repeaters).

## Getting around

![Home](docs/images/en/home.webp)

- The **rail on the left** goes from Home to Messages, Contacts, Map and
  Options; only the active tab is lit.
- The **status bar** shows the time, the Bluetooth icon (when it is used),
  Wi-Fi and battery, a crossed bell in Do not disturb and a crossed cloud in
  Offline.
- Lists scroll with a finger. A **long press** opens more actions (on a
  message, a conversation or a contact).
- The keyboard has letters (QWERTY, AZERTY or QWERTZ), digits, symbols and
  emoji. Shift twice locks capitals.
- **Accents (from 0.9.54)**: keep your finger on a letter (a, c, e, i, l, n,
  o, s, u, z…); its accented forms show above it (à â á ä ã å æ ā ă ą for a).
  Touch the one you want: it replaces the letter; touch beside to keep the
  letter. Capitals have theirs. No microSD needed.
- **Emoji and alphabets (from 0.9.53)**: CORE5 shows about 1,400 colour emoji
  and the country flags (🇫🇷, 🇵🇱…), as they come from the mesh; the keyboard
  offers 363 of them, in pages. The letters of the European languages
  written in Latin script show too: Polish, Czech, Hungarian, Romanian,
  Turkish, Croatian, Baltic languages… (ß, å, ø, ą, ł, ż, č, ő, ș, ², ½…). It is all in the
  firmware: **no microSD card needed**, and no Internet. An emoji made of
  several others (a family, a job) shows its parts side by side, and 1️⃣
  shows as 1.
- **Chinese characters (from 1.0.7)**: those of the Chinese interface
  (about 700, at 13 and 20 px, and the titles large), in the firmware, no
  microSD needed. A name or message received in Chinese shows those
  characters. **From 1.0.9**, Options › Keyboard and language › **GET
  CHINESE CHARACTERS** downloads the 3,000 common characters still missing
  (about 0.9 MB, in `core5/fonts`), used after a restart: it needs Wi-Fi,
  **no microSD** (without a card, the file goes to the Tab5's memory). The
  superscript digits (⁰, ⁴ to ⁹) of node names show too since 1.0.9.

  ![Options › Keyboard and language: packs up to date, Chinese characters](docs/images/en/options-keyboard.webp)

**Home** shows the LoRa settings in use (frequency, SF, CR, BW), the **cloud
of dots** of the nodes heard most recently, at their real bearing (north up)
and real distance from your position, and the **network** panel: nodes heard
in the last hour, last signal, unread messages, your last advert and an
**ADVERTISE** button. The **RADIO · BLUETOOTH** chip (or USB, GROVE) at the
top of the panel opens the RADIO window.

**Banners** tell of a new message, a new contact, a radio lost or back, or a
new version. They slide down from the top; a touch takes you there.

<p align="center"><img src="docs/images/en/banner.webp" alt="A new message banner sliding down from the top" width="760"></p>

## Messages

![Messages](docs/images/en/messages.webp)

Three cards sort the conversations: **CHANNELS**, **DM** (direct messages)
and **ROOMS**. Each says how many conversations it holds; a **pink badge**
counts the unread messages. **ALL READ** clears them.

![A conversation](docs/images/en/conversation.webp)

- Each conversation keeps its last **200 messages**: 50 shown, **EARLIER
  MESSAGES** at the top adds 50. They come back after a restart.
- **Long press on a message**: its **Info**, resend it, delete it from this
  Tab5, or see its **path on the map**.
- **Reply** (long press on a message received in a channel or a room): CORE5
  puts the sender's `@[name]` at the start of your answer, as the MeshCore
  apps do, which show it as a mention. In a private conversation, everything
  you write already goes to that contact. No microSD needed.
- **Long press on a conversation**: delete its history, or remove the
  channel.
- **10 conversations** at most in all. The counter next to the field says how
  many characters are left.

![The keyboard, with emoji](docs/images/en/keyboard.webp)

### Message info

A long press on any message, then **Info**: who sent it, when it was sent
(by the sender's clock) and received, its state, its route (direct, or flood
and through how many repeaters), its signal (SNR and RSSI) and how many times
your radio heard it. For a received message, **Repeaters it came through**
lists every path heard, from the sender to you, with the names of the
repeaters known.

![The info of a message received by two paths](docs/images/en/message-info.webp)

<p align="center"><img src="docs/images/en/info.webp" alt="A long press on a message, then Info" width="760"></p>

- **PATH ON THE MAP**: that path on the map, up to the sender if it
  advertises its position.
- **TRACE-ROUTE**: a trace-route to the sender, to see the route now.
- These details come from the radio and stay in RAM: a message read back
  from the history after a restart no longer has them. A message that came
  along a **direct route** carries no list of repeaters: TRACE-ROUTE then
  shows the route to the sender.

### Quick replies

The **⚡** button beside the field offers up to **10 ready-made sentences**.
One touch puts the sentence into the field, after what is already typed: you
can complete it, then **SEND**. A sentence too long for the conversation is
not cut: it is refused.

![Quick replies, beside the field](docs/images/en/quick-replies.webp)

Set them in **Options › Keyboard and language › Quick replies**: touch a
sentence to change it, **↑** moves it up, the bin removes it, **ADD** makes a
new one, **EXAMPLES** puts the examples back. They are kept with or without a
microSD, and in backups.

![Options › Keyboard and language › Quick replies](docs/images/en/options-quick-replies.webp)

### Share a position (from 1.2.2)

The **📍** button beside the field puts **your position** into the message,
written as `44.49850 N, 0.16600 E` (the way **COPY** writes it on the map),
after what is already typed. It takes, in this order: the **GPS fix**, the
**fixed position** (Options › Position and map) or the **point you touched
on the map**. Never the approximate position (Internet address), which is not
where you are: the button then says so and adds nothing. A line above the
field says which position went in. You can still change or remove it before
**SEND**.

![The 📍 key and a received position](docs/images/en/position-share.webp)

Every message with coordinates in decimal degrees in it (yours, or from any
MeshCore app: `44.4985, 0.166`, `44.49850 N, 0.16600 E`) shows
**📍 ON THE MAP** under its text. Degrees and minutes (`44° 29.910'`) are not
recognised; numbers with too few decimals are not taken for a position
either. One touch opens the map on that point, with the sender's name, a
line from your position and how far it is.

![A received position on the map](docs/images/en/position-map.webp)

No microSD needed (the map tiles, if you want a background, are on the
microSD or downloaded: see Map).

### Channels

Broadcasts, without a delivery receipt. **+ CHANNEL** offers the **Public**
channel, a **#hashtag channel** (by its name), **create a private channel** (a
key made here, shared by QR code) and **join a private channel** (its name and
key, or its QR code scanned with the Tab5's camera).

Under a message you sent, CORE5 shows how many times a repeater relayed it. If
no relay is heard within 30 s, the bubble turns red: **long press › Resend**.

**Path on the map.** A long press on a relayed message offers **Path on the
map**: the route in amber, from your position to each repeater with a known
position (numbered, named), the view framed on it. An unknown repeater keeps
its ID (e.g. "B7"); the **✕** clears the route. For a received message, the
route goes on to the sender when it advertises its position.

The route starts from your position: GPS, fixed position or a point chosen on
the map (long press, SET POSITION HERE). Without one, CORE5 takes the last
position your radio advertised. Otherwise the approximate position from your
Internet address starts it, **dashed**, when it is within 150 km of the
route's first point (you hear that relay, so you are within its range).
Farther, it is refused: a Starlink connection can place the Tab5 in Paris, and
the map says how many kilometres off it is. When none is known, the route
starts at the first repeater and the map says so. No microSD needed.

### Direct messages and rooms

Direct messages have a delivery receipt (two ticks). Without a receipt, CORE5
resends by itself up to 3 times, the last one flooded through the repeaters.
**Long press › Resend** always works.

**Rooms** are room servers that keep the history; CORE5 asks for the password
the first time.

## Contacts

![Contacts](docs/images/en/contacts.webp)

- **DISCOVER** looks for the nodes in direct range; **ADVERTISE** announces
  you (long press: flood).
- Three cards: **CLIENTS** (companions and apps), **REPEATERS**, **ROOMS**;
  sensors have their own mark.
- **Search** by name or by the start of a key (for example `C005`).
- **MY QR** shows your contact as a QR code; **SCAN** reads someone else's
  with the camera. The reader only accepts the MeshCore QR codes of a contact
  or a channel (`meshcore://contact/add` and `meshcore://channel/add`); for
  any other code it shows **Invalid QR code** and keeps aiming. Nothing is
  added or joined before you confirm. No microSD needed.
- Up to 500 nodes are kept; the list shows 40 at a time.

<p align="center"><img src="docs/images/en/discover.webp" alt="DISCOVER: the nodes in range answer one by one" width="760"></p>

### A node's sheet

Touch a repeater, or long-press a contact, to open its sheet (a simple touch on
a contact opens its conversation).

![A repeater's sheet, with its status and a trace-route](docs/images/en/node-sheet.webp)

- Signal (RSSI, SNR), hops, last advert, advertised position and distance.
- **ADD TO FAVORITES**: a favourite is never removed by the clean-up of
  inactive contacts.
- **RENAME**: give it the name you want (see below).
- **TRACE-ROUTE**: follows the route the radio knows to this node, there and
  back, with the SNR at each hop.
- **ON THE MAP** (when the route goes through repeaters): the route on the
  map, up to the node itself if it advertises its position.
- **ASK FOR STATUS** (repeater: battery, noise, packets, airtime) or **ASK
  FOR READINGS** (sensor).
- **ADMIN** (repeater, from 1.2.0): manage it remotely with its admin
  password (see below).
- **AIM** (repeater, from 1.2.1): point your antenna at it, measure after
  measure (see below).

<p align="center"><img src="docs/images/en/trace.webp" alt="A trace-route: sent, then the answer hop by hop" width="760"></p>

<p align="center"><img src="docs/images/en/route.webp" alt="ON THE MAP: a contact's route drawn on the map" width="760"></p>

### Administer a repeater remotely (from 1.2.0)

If you have a repeater's **admin password**, you manage it from the Tab5,
over the radio, without going near it: the repeater's sheet › **ADMIN**.

![Logging in as admin](docs/images/en/admin-login.webp)

1. Type the admin password, leave **REMEMBER** checked, then **CONNECT**.
   The repeater answers within a few seconds (up to 30 s far in the mesh).
2. Once logged in, one touch is enough for:
   - **VERSION**: its firmware (`ver`);
   - **NEIGHBOURS**: the nodes it hears, by name when the Tab5 knows them,
     how long ago and their SNR (`neighbors`);
   - **CLOCK**: its time (`clock`); **SET CLOCK** sets it from your radio's
     (`clock sync`);
   - **ADVERT**: it advertises at once (`advert`);
   - **RENAME**: its name, for everyone this time (`set name`);
   - **TX POWER**: its transmit power in dBm (`set tx`);
   - **ADVERT INTERVAL**: hours between two flood adverts, 3 to 48
     (`set flood.advert.interval`);
   - **REBOOT**: two touches, so it is never done by mistake. It does not
     answer (it restarts): log in again a little later;
   - **LOG OUT**.
3. The **CONSOLE** takes any command of the MeshCore repeater (`get radio`,
   `set advert.interval 240`, `help`…). It keeps the last 16 commands with
   their answers; **↑** recalls the earlier ones.

![The administration console](docs/images/en/admin-console.webp)

> [!NOTE]
> A remembered password is kept **for that repeater only**, encrypted
> (AES-256-GCM) with this Tab5's key in `core5/admin.bin`, like the Wi-Fi
> passwords: on the microSD, or in the **Tab5's memory** without a card.
> **No microSD needed.** 16 repeaters at most (the one used longest ago
> leaves first). **FORGET** erases it; a password the repeater refuses is
> forgotten by itself. It never appears in the logs, and the emergency wipe
> removes it.

> [!TIP]
> A password giving **guest** rights only is not enough: the sheet says so.
> One command at a time; with no answer in time (repeater out of range,
> message lost), the line says so and you can send it again.

### Point your antenna at a repeater (from 1.2.1)

For a directional antenna (Yagi, patch) or just to find the best spot: the
repeater's sheet › **AIM**. The Tab5 measures the link again and again, one
measure every 3 to 5 s (a trace-route each time).

![Antenna pointing](docs/images/en/pointing.webp)

- **IT HEARS YOU**: the SNR the repeater received your radio with (uplink);
  **YOU HEAR IT**: the one your radio received its answer with. Coloured from
  pink (weak) to green (strong), with the **best** of each direction since
  it opened.
- **Signal of the answer**: its RSSI in dBm, and how many measures were sent
  and answered.
- The **bars**: the last 40 measures, the weaker direction of each; a low
  grey bar is a measure with no answer.
- **BEEP**: one beep a measure, higher as the link gets better (the weaker
  direction counts). It sounds even in Do not disturb, as long as the volume
  is above 0. **START AGAIN** clears the history and the best.
- Turn the antenna slowly, a little at a time, and wait for a measure before
  turning again. Measures stop as soon as you close the window.

No microSD needed. An SNR above 0 dB is comfortable; below about −7 dB (SF8),
messages get through poorly.

### Rename a contact or a repeater

**RENAME** in a node's sheet. The chosen name comes before the one its owner
gives, everywhere: Contacts, Messages, map, Home, banners and trace-route. It
stays even when the owner changes theirs. The **advertised name** stays shown
in small ("advert: …") and the search finds both. **ADVERTISED NAME** goes back
to it; so does an emptied field.

![RENAME, in a repeater's sheet](docs/images/en/rename.webp)

![The chosen name, and the advertised one in small](docs/images/en/contacts-renamed.webp)

> [!NOTE]
> This name stays **on this Tab5**: nothing is sent on the air, and your
> radio keeps the name the node advertises. MeshCore rewrites a contact's name
> at each of its adverts, so CORE5 keeps it itself, by the node's public key
> (`core5/config/names.txt`). It survives restarts and updates, and backups
> include it.

The **advertised** name updates by itself: a node DISCOVER found without a
name ("Repeater 86FE2E") takes its name at its next advert, and a node renamed
by its owner is renamed in CORE5 too.

### Everything DISCOVER learns of the repeaters

After each DISCOVER, CORE5 asks the nodes that answered, one by one (the line
under the buttons says "asking them: 2/3"). For each:

| Step | What it gives | On air? |
| --- | --- | --- |
| Your radio's record | name, **advertised position**, route, favourite | no |
| Your radio's advert cache | when its last advert came, how many hops | no |
| Anonymous "owner" request | its name, its owner's text | yes, direct range |
| Anonymous "clock" request | its time (ahead, behind), forwarding off | yes |
| Guest login (empty password) | opens the rest | yes |
| Status | battery, uptime, noise, packets, airtime, last SNR | yes |
| Firmware | its version | yes |
| Neighbours | the nodes it hears best, with their SNR | yes |

Everything shows in its sheet (touch it in Contacts), under the buttons. When
a repeater has a guest password, the sheet says so and stops there. Packets
are spaced, a node asked less than 2 minutes ago is not asked again, and
nothing is ever changed on the repeater.

**The position only comes from the repeater's own advert**: if its owner set
no latitude and longitude, no exchange can give it. But CORE5 now takes it
from **every** advert (before, only the name was), and keeps it: a repeater
seen before stays in place on the map and in a message's path, even before
its next advert.

This lives in the **Tab5's memory** (`core5/config/nodes.txt`), with or
without a microSD, 64 repeaters, rooms and sensors at most (the oldest leave
first). People's positions are not kept. The emergency wipe erases it.

## Map

![The map, with a message's path](docs/images/en/map-path.webp)

- Without any key, the basemap is **OpenStreetMap dark** (or light). With
  your own key, **CARTO Dark Matter** or **Geoapify**, and since 1.0.9 their
  light versions **CARTO Positron** and **Geoapify Positron**. With the
  **DAY** theme, a dark map (Dark Matter, OpenStreetMap dark) is lightened
  as it shows: light ground, dark roads and text (1.0.11). In night vision
  the dark map comes back, in red. Your own tiles can go
  on the microSD in `core5/maps` ([notes on the maps](docs/MAPS.md)).
- Drag to move, **pinch** to zoom, **+** and **−**, the arrow to come back to
  your position. A long press gives the point's coordinates.
- Nodes show at the position they advertise: disc = client, diamond =
  repeater, square = room, triangle = sensor. Hollow: heard but not in your
  contacts; faded: no news for a day.
- Your position comes from the **GPS**, a **fixed position** (Options ›
  Position and map), a **point chosen on the map** (SET POSITION HERE), or
  an **approximate area** from your Internet address. That area is never
  sent on the mesh.
- To remove a chosen point, touch its marker: its **POINTED POSITION** card
  opens, **REMOVE** hands over to the GPS, the fixed position or the
  approximate area. Works without a microSD.
- Tiles are kept in a cache on the microSD or, without a card, in a small
  cache in the Tab5 memory (about 1.5 MB); Options › Storage and backups
  shows its size and empties it.

*On this page's pictures, the simulator is offline: the map has no basemap,
only its grid.*

### Get a map key (optional)

OpenStreetMap works with nothing to do. For the **CARTO Dark Matter** basemap
or for **Geoapify**, you need your own key, free:

| Provider | Where to make your key | Good to know |
| --- | --- | --- |
| **CARTO** (Dark Matter) | [carto.com/basemaps/apikey](https://www.carto.com/basemaps/apikey/) | No account: the key comes by email within a minute. Free for non-commercial use (up to 5 million tiles a month). Online only |
| **Geoapify** | [myprojects.geoapify.com/register](https://myprojects.geoapify.com/register) | A free account, no credit card. Create a project: its first key is made by itself, copy it. Also used for offline maps and the approximate position |

Then, on the Tab5: Options › **Position and map** › Map › **SET** › **API
KEYS** › **ENTER**, and paste or type the key. CORE5 checks it with the
provider: it is only shown valid once the provider accepts it. It is kept
encrypted for this Tab5, shown only by its last four characters and never in a
log ([more on the keys](docs/MAPS.md#api-keys)).

## Options

![Options](docs/images/en/options.webp)

At the top, the one-touch **quick settings**: Wi-Fi, GPS, Night vision, Do not
disturb and Offline (no Internet request at all). Below, one tile per page.
Back to the tiles from a page: **‹ OPTIONS**, or **Options** in the left
rail (1.0.12).

| Page | What it sets |
| --- | --- |
| Profile and adverts | name, public key, automatic advert, position in adverts |
| LoRa radio | radio module (AUTOMATIC, USB, Bluetooth, Grove), MeshCore preset, power, path IDs, radio survey |
| Contacts | automatic add, clean-up of inactive contacts |
| Notifications | sounds, volume, touch click, Do not disturb (scheduled too), new contact alert |
| Position and map | GPS, fixed position, basemap, API keys, cache, approximate position |
| Wi-Fi | networks, passwords, Internet check |
| Date and time | automatic or manual time, time zone (automatic from the position) |
| Storage and backups | card content, clean-ups, backups, microSD data, reset |
| Screen and lock | theme, backlight, text size, animations, screensaver, sleep, lock, PIN code, emergency wipe |
| Keyboard and language | QWERTY, AZERTY or QWERTZ, 12 or 24 h, language packs, quick replies |
| Diagnostics | battery curve, memory, device, logs, report a problem |
| Update and about | version, SEARCH, automatic check, beta versions |

### LoRa radio

![Options › LoRa radio](docs/images/en/options-radio.webp)

**Radio module** chooses the link and shows what answers, the radio's battery
and, over Bluetooth, the search and the PIN. **EDIT** changes the MeshCore
preset: every node that talks to you must have the same frequency, bandwidth,
spreading factor and coding rate.

### Screen and lock

![Options › Screen and lock](docs/images/en/options-screen.webp)

![The four themes: violet, amber, glacier and day](docs/images/en/themes.webp)

- **Theme (from 1.0.7)**: the colours of the screens, **VIOLET** (the
  original ones), **AMBER** (amber on warm black, like a radio terminal),
  **GLACIER** (glacier blue and mint on night blue) or **DAY** (light, dark
  text, to read in full sun). The screens take their colours as they are
  built: a new theme applies after **RESTART**. No microSD needed.
- **Backlight**: from **1 %** to 100 % (from 1.1.4; 10 % before), by 1 % under
  10 % and by 5 % above: the lowest values save the most power, useful without
  the battery. Slide the knob, or use **−** and **+** for exact steps (1.1.5).
  On some screens (ST7121) the light no longer drops below about 25 %: the
  screen's LED driver keeps a minimum current, whatever the frequency
  (checked at 200 Hz, 1 kHz, 5 kHz and 20 kHz). At night, use **night vision**
  instead. No microSD needed.
- **Night vision**: NORMAL or NIGHT VISION, a red filter over the whole
  screen to keep your eyes adapted to the dark, over any theme; it applies at
  once. With the **DAY** theme (1.0.9), the filter first turns the brightness
  over: the light ground goes black and the text bright red, as with the dark
  themes; since 1.0.10 the grey subtitles, borders and accents are as
  readable there as on a dark theme.

  ![Options in night vision: violet theme and day theme](docs/images/en/night.webp)
- **Automatic night vision (1.0.12)**, an option, **OFF** by default: **HOURS**
  (21:00 to 07:00 to begin with, set by the half hour, like the scheduled Do
  Not Disturb) or **SUN** (from sunset to sunrise, worked out from the Tab5's
  position and the date; without a position, the hours). The Night vision
  quick button still switches it by hand until the next turn. No microSD
  needed.
- **Text size**: NORMAL or LARGE, drawn sharp at their size; applies after
  **RESTART**.
- **Animations** (on by default): the screen fades in at start-up, a fade to
  black on closing, banners slide in. The fades are done by the backlight: they
  cost the drawing nothing.
- **Screensaver (1.0.9)**: three styles, **CLOCK** (the time, the date and
  three pills), **RADAR** (a slow sweep over the nodes heard, placed as on
  Home, the time below) and **WATCH BOARD** (the time and a short log: unread
  messages, nodes heard, the last one heard, the radio, the battery). No
  microSD needed.

  ![RADAR screensaver](docs/images/en/saver-radar.webp)

  ![WATCH BOARD screensaver](docs/images/en/saver-board.webp)
- **Sleep and lock**: screensaver (time and summary), screen off, lock, and
  the **PIN code** (4 to 6 digits; after 5 mistakes, a wait that doubles each
  time, 5 minutes at most).
- **Emergency wipe**, under the PIN code (see below).

### Position and map, Wi-Fi

![Options › Position and map](docs/images/en/options-position.webp)

![Wi-Fi: the networks found](docs/images/en/options-wifi.webp)

### Storage and backups

![Options › Storage and backups](docs/images/en/options-storage.webp)

**Content** shows what CORE5 keeps, by type, and the free space. **EMPTY**
(map cache), **CLEAR** (logs) and **KEEP THE LATEST** (backups) each ask for
**CONFIRM**. Permanent maps, message history and settings are never erased
from here.

### Diagnostics

![Options › Diagnostics](docs/images/en/options-diagnostic.webp)

The battery curve, the memory of the Tab5 and of the microSD, the device, the
logs, and **Report a problem** with the report page's QR code.

Since 1.1.7, the logs also keep **display underruns** (the blue-cyan flash,
with the time) and when the computer stopped reading the USB log.

## Your data and privacy

Everything CORE5 keeps is in the `core5/` folder of the microSD, or in the
Tab5's memory when it started without a card:

| Folder or file | Content |
| --- | --- |
| `core5/config/` | settings (`prefs.txt`, `map.txt`), PIN hash, nodes already announced, names given to nodes (`names.txt`), quick replies (`quick_replies.txt`) |
| `core5/history/` | message history, one encrypted file per conversation |
| `core5/keys.bin`, `core5/wifi.bin`, `core5/admin.bin` | API keys, Wi-Fi passwords and repeater admin passwords (1.2.0), encrypted |
| `core5/lang/` | language packs |
| `core5/backup/` | exported settings (never a key, a password or a channel key) |
| `core5/logs/` | logs written on demand for a report |
| `core5/cache/` | map tiles kept while browsing |
| `core5/maps/` | permanent maps you add |
| `core5/battery.txt` | the battery curve |

- Keys, Wi-Fi passwords and history are encrypted (AES-256-GCM) with a key
  derived from this Tab5's chip: the card read elsewhere shows nothing.
- The PIN is kept as a salted, stretched hash, never in clear. The Bluetooth
  companion's keys stay in the Tab5, never in the settings.
- No key, password or position ever appears in the logs, even partly.
- CORE5 never formats the card.

### With or without a microSD

The Tab5 has its own storage (about 3.9 MB, in its flash), used by itself
when it starts without a card. Updates over Wi-Fi never erase it.

| | Without a microSD | With a microSD |
| --- | --- | --- |
| Settings, PIN, language, language packs | ✅ Tab5 memory | ✅ |
| Message history (encrypted), nodes already seen | ✅ Tab5 memory (3.9 MB shared) | ✅ |
| Wi-Fi passwords, map API keys, repeater admin passwords | ✅ Tab5 memory | ✅ |
| Names given to nodes, quick replies | ✅ Tab5 memory | ✅ |
| What DISCOVER learns of repeaters (positions, owners…) | ✅ Tab5 memory | ✅ Tab5 memory too |
| Battery curve | ✅ Tab5 memory | ✅ |
| Backups and restore | ✅ Tab5 memory, and a copy on the computer with **SEND OVER USB** (0.9.51) | ✅ can be copied to a computer |
| Updates over Wi-Fi | ✅ | ✅ |
| The right time from power-on (the Tab5's clock, 0.9.51) | ✅ | ✅ |
| **Online** map | ✅ small cache of about 1.5 MB in the Tab5 memory (0.9.53) | ✅ kept in a cache (512 MB by default) |
| Message info | ✅ (RAM, never kept) | ✅ (the same) |
| **Downloaded map areas**, permanent maps (`core5/maps`) | ❌ | ✅ |
| **Logs** (WRITE THE LOGS, `core5_log.py --sd`) | ✅ Tab5 memory, the 3 latest kept (0.9.51) | ✅ |

In short: **only downloaded map areas and permanent maps need a microSD.**

### Without a microSD card: making the most of CORE5 (from 0.9.51)

A Tab5 without a microSD does nearly everything. Four settings and habits to
make the most of it:

1. **The right time from power-on.** The Tab5 has its own clock (RX8130CE),
   which keeps running while the Tab5 is off, as long as the battery is in.
   CORE5 sets it at each trusted time (GPS or network) and reads it at
   power-on: the time is right even before the Wi-Fi or the GPS. The serial
   log says `time from the Tab5 clock: …`. A time set by hand is kept there
   too, but never handed to your radio as a trusted time. With the battery
   out for too long, the clock loses the time: CORE5 then waits for the GPS
   or the network, as before.
2. **A small offline map, by itself.** The online map tiles you look at are
   kept in the Tab5 memory, up to about **1.5 MB** (a few dozen tiles): your
   neighbourhood and the places you often go to stay on screen without
   Internet. The oldest go by themselves. To get it: look once, with the
   Wi-Fi on, at the places you want to keep, at the zooms you care about.
   Areas downloaded in advance and permanent maps stay for the microSD: they
   would fill the memory.
3. **Logs in the Tab5 memory.** Options › Diagnostics › **Logs** › **WRITE
   THE LOGS** writes them to the Tab5 memory; the **3 latest** are kept, the
   oldest go by themselves. **SEND OVER USB** then hands them to the
   computer, with the Tab5 plugged in
   ([core5_log.py](#without-the-page-core5_logpy)):

   <!-- os -->
   <details><summary>🪟 Windows · PowerShell</summary>

   ```powershell
   py core5_log.py -p COM3 --sd        # then SEND OVER USB on the Tab5
   ```

   </details>
   <details><summary>🍎 macOS · Terminal</summary>

   ```sh
   ~/core5-venv/bin/python3 core5_log.py -p /dev/cu.usbmodem1101 --sd # then SEND OVER USB on the Tab5
   ```

   </details>
   <details><summary>🐧 Linux · bash / fish</summary>

   ```sh
   python3 core5_log.py --sd           # then SEND OVER USB on the Tab5
   ```

   </details>
   <!-- /os -->
4. **A backup kept safe on the computer.** Options › Diagnostics › **Backups** ›
   **EXPORT** writes it to the Tab5 memory, then **SEND OVER USB** sends an
   exact copy to the computer, with the same `python3 core5_log.py --sd`
   command. Keep that file: to put it back in a Tab5, copy it into
   `core5/backup` on a microSD, then **RESTORE**. Restoring straight from the
   computer does not exist yet.

### Emergency wipe

Options › Screen and lock › **HOLD TO ERASE EVERYTHING** (a long press), then
**ERASE**. In one go, CORE5:

1. removes every contact and repeater kept by **your radio**;
2. erases the message history, the positions heard, the Wi-Fi passwords, the
   repeater admin passwords, the map keys, the names given to nodes, the quick replies, the backups, the
   logs and the map cache, on the microSD **and** in the Tab5's memory;
3. restarts.

The settings, the PIN code, the language packs and the permanent maps stay.
So do the channels kept by the radio: remove a private channel from Messages
if needed.

![Emergency wipe](docs/images/en/wipe.webp)

> [!NOTE]
> Files are deleted, not overwritten. What was encrypted (history, keys,
> Wi-Fi passwords) stays unreadable without this Tab5 anyway; for the rest, a
> recovery tool could still find traces on the microSD.

> [!WARNING]
> The PIN protects the screen, not the card: whoever has both the Tab5 and its
> microSD can read them. Neither flash encryption nor secure boot is used. A
> forgotten PIN: remove `core5/config/pin.txt` from the card on a computer.

## Report a problem

The fastest way to get a problem fixed: the **report page** records the Tab5's
log in your browser, keeps only what helps, and lets you send it.

<p align="center">
  <a href="https://pierre747.github.io/Core5/report/"><img src="docs/readme/button-report-en.svg" alt="Report a problem" width="440"></a>
</p>

### With the report page (recommended)

1. Plug the Tab5 into a computer with a **data** USB-C cable and open
   [pierre747.github.io/Core5/report](https://pierre747.github.io/Core5/report/)
   (or scan the QR code in Options › Diagnostics) in **Chrome, Edge or Opera**
   (Firefox and Safari cannot talk to a USB serial port). Close any other
   program using the port first.
2. Press **CONNECT** and choose the Tab5 (*USB JTAG/serial debug unit*).
   Leave *Restart the Tab5 first* ticked: its start is part of the report.
3. Do again, on the Tab5, what goes wrong. Then press **STOP**.
4. Optional: to add the logs (microSD or Tab5 memory), while recording, on the Tab5: Options ›
   Diagnostics › **WRITE THE LOGS**, then **SEND OVER USB**.
5. Write in a few words what happened, read the report, then **DOWNLOAD THE
   REPORT**, **COPY**, or **OPEN A GITHUB ISSUE**.

### What the report keeps, and what it never does

| Kept | Left out or masked |
| --- | --- |
| The firmware version and build, the start reason, the screen | Every information line: names, networks, positions, messages |
| Warnings and errors, counted, one example of each | Names in quotes (Wi-Fi networks, nodes), IP and MAC addresses |
| A crash report, if there is one | Long hexadecimal runs (keys), `key=` and `password=` values |
| The problem lines of the microSD logs | Pictures (the QR reader's one) |

Everything happens in your browser: the page sends nothing by itself, and you
see the report before sending it.

### Without the page: core5_log.py

The package holds the same tool for the terminal. It finds the Tab5 by itself,
restarts it, records 2 minutes (`-s 300` for 5) and files the log in
`core5-logs` in your home folder, with a summary: the starts, the problems,
the memory and, for a long recording, its trend ("steady" when nothing
leaks). To record an update, start it **before** pressing INSTALL.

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

`core5_log.py --sd`, then **SEND OVER USB** on the Tab5, copies the logs
of the microSD (or of the Tab5 memory) into `~/core5-logs/sd_<date>/` without
taking the card out. Then **ERASE
THE SENT LOGS** on the Tab5, then **CONFIRM**, removes exactly the files sent.
Attach the files to a [report on GitHub](https://github.com/Pierre747/Core5/issues).

## Troubleshooting

**The chip says NO MODULE.**
- USB companion: it needs the **USB** firmware
  ([MeshCore flasher](https://flasher.meshcore.io)) and the **USB-A** port;
  Options › LoRa radio › Radio module says what the USB port saw.
- Bluetooth companion: it must not be connected to any phone; press
  **SEARCH** near it.
- Unit C6L: in the Grove port, in Grove mode, with a MeshCore companion
  firmware ([web flasher](https://pierre747.github.io/meshcore-m5stack-unit-c6l/)).

**No Bluetooth companion found.** Most often, a phone is still connected to
it: a connected companion stops showing. Check its firmware too (**Bluetooth
Companion**), then bring it closer.

**Nobody gets my messages.** Every node must have the same LoRa settings
(Options › LoRa radio). Announce yourself (long press to flood) and look at
the noise in the radio survey.

**The radio hardly receives anything** (USB companion). Look at the noise
floor in Options › LoRa radio › Radio survey: above −100 dBm, something is
jamming. The first suspect is **the cable**: a cable with an LED or a display
between the Tab5 and the companion can jam the radio (issue #9). Use a plain
data cable, and move the antenna a little away from the Tab5.

**No map.** Without Wi-Fi, only the tiles already in the cache or on the card
show. The *Offline* quick setting blocks every Internet request.

**No GPS position.** GPS module V2: check switches **2 and 7** are ON (the
others OFF) and mount the module with the Tab5 off. Unit GPS on the Grove
port: the radio must not be in GROVE mode ([the Grove
port](#other-m5stack-gps-from-0951)). The serial log says `GPS found on …`
when the GPS is heard. Then let the first fix come outdoors or near a window.

**A contact name shows a gap.** It is a character no CORE5 font can draw yet
(a star, a decorative letter, a non-Latin script). Since 1.0.1, the serial
log says so, each character once: `text: no glyph for 2605 1D4D0` (Unicode
codes in hexadecimal). Attach that log to a report so it can be added. The gap
can show as an empty box. A name whose bytes were damaged by the device that
sent it shows a box too: since 1.0.2, the log notes it as `FFFD`.

**The Tab5's internal memory is almost full.** Since 1.0.1, when it is more
than half full, the serial log details at start what takes it, folder by
folder, even with a microSD card in (from 1.0.2): `internal storage: …` lines, and the
space no file takes. Attach that log to a report.

Since 1.0.3, CORE5 repairs it by itself at start when more than 1 MB is taken
by pieces no file uses (left by power cuts during a write): it keeps the files
in memory, copies them to the microSD card first when there is one
(`core5/backup/internal-repair`), formats the internal memory and puts the
files back. Map tiles kept there are not put back: they come back from the
Internet. The log says so (`internal storage repaired: …`). Without a microSD
card, the repair happens too.

**The language did not change.** It applies after **RESTART**. If the page
says the pack is older than the firmware, press **UPDATE**.

**INSTALL refuses the update (signature).** The downloaded file is not signed
with the same key as the running version, or it is damaged: nothing changed. A
Tab5 flashed with a self-built (unsigned) version accepts no update over
Wi-Fi: flash the Release version by USB.

**The Tab5 went back to the old version.** The new one did not reach the
screens: the Tab5 went back to the previous one, as planned. The serial log
says so; attach it to a report.

**The Tab5 restarts by itself and says "Power too weak".** Its supply
dropped (a brown-out): the log says `start: BROWN-OUT`. It happens most
without the battery, on a computer's USB port or a small USB-A adapter,
when Wi-Fi, the USB radio and the screen all draw at once. Use a 5 V 3 A
supply on USB-C, or put the battery in. Since 1.1.1, quick charge stays off
until a real battery has been seen for a minute (`quick charge allowed` in the
log), and the banner after a brown-out no longer beeps: both ask less of a weak
supply. Since 1.1.3, the session after a brown-out starts gently: screen at
most at 30 % (moving the brightness lifts it) and Wi-Fi once the radio is
ready; after two brown-outs in a row (from 1.1.5, a restart through USB
during brown-outs counts: a weak computer port drops the USB link first;
from 1.1.6, a restart through USB in the first 30 seconds too),
Wi-Fi stays off until you switch it on
in Options (a Bluetooth companion, which goes through the Wi-Fi chip, waits
with it). Brown-outs no longer put your settings back or the previous
program. This works without a microSD card.

**The whole screen flashes cyan for a moment.** Since 1.1.2, the serial log
notes what the screen and its link went through at that moment: `panel: no
frame for …`, `panel link (MIPI-DSI) errors …`, with the time of day. Record
a log with `core5_log.py --no-reset` until it happens, note the time, and
attach it to a report. This works without a microSD card.

**Something else.** [Report it](#report-a-problem): it takes two minutes, and
the report says what went wrong.

## Known limitations

- One Bluetooth companion at a time (up to four stay paired).
- An emoji made of several (a family, a job, a skin tone) shows its parts
  side by side; non-Latin scripts (Cyrillic, Greek, Arabic, Asian…) do not
  show.
- Boards with a USB-to-serial chip (CP210x, CH34x, FTDI) are not checked on a
  real board yet; the Prolific PL2303 chip is not supported.
- 10 conversations at most (channels, direct messages and rooms together);
  500 nodes; 200 messages per conversation.
- The emergency wipe deletes files without overwriting them, and keeps the
  radio's channels.
- The Tab5's ESP32-C6 Wi-Fi module is never updated by CORE5: the serial log
  shows a version warning at start-up (`major version mismatch`), expected.
- M5Stack's **Tab5 Keyboard** (A164), which clips onto the side port
  Ext.Port1, is not supported yet: planned once it can be tried on a real
  Tab5. Other keyboards and mice (USB or Bluetooth) are not planned.
- A Tab5 on a version older than 0.9.20 is installed once by USB (full
  image): the memory was reorganised.
- Built for ESP32-P4 revision 1.x (`esptool` shows it); a revision 3.x chip
  needs a rebuild (see below).

## For developers

CORE5 is written in C99 with [LVGL](https://lvgl.io). The screens (`src/ui/`)
and the application (`src/app/`) are the same in the desktop simulator and on
the Tab5; only what touches the board lives in `firmware/main/tab5_*.c`.
Rules: [AGENTS.md](AGENTS.md); hardware limits every proposal is checked
against: [CONTRAINTES_TAB5.md](docs/CONTRAINTES_TAB5.md); technical notes:
[FIRMWARE_TAB5.md](docs/FIRMWARE_TAB5.md).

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

The `lvgl/` and `FreeRTOS/` submodules must be at the recorded revisions
(`git submodule update --init --recursive`). The generated fonts are in the
repository.

### The simulator

You need a C compiler, CMake, make or Ninja, and SDL2 with its headers.
Checked on CachyOS Linux.

<!-- os -->
<details><summary>🪟 Windows · PowerShell</summary>

```powershell
wsl --install -d Ubuntu     # once, then restart Windows
wsl                         # then, in Ubuntu, the commands of the Linux tab
```

The simulator needs Linux tools: on Windows it runs in WSL (Linux inside Windows), with the commands of the Linux tab (Debian, Ubuntu).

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

In VS Code: open `simulator.code-workspace`, choose **Debug LVGL demo with
gdb**, press **F5**. The logical resolution is always 1280 × 720;
`MESHCORE_SIMULATOR_ZOOM=0.75 ./bin/main` gives a smaller window and
`MESHCORE_SIMULATOR_SIZE=320x480 ./bin/main` the compact layout.

<details>
<summary>Mouse and keyboard in the simulator</summary>

- The **wheel** (or two fingers on a touchpad) scrolls the area under the
  pointer; on the map, it zooms. Shift + wheel: horizontal scrolling.
- **Left click held and dragged** scrolls like a finger; the scrollbar can be
  grabbed.
- **Esc** closes the panel, menu or editor on top; a click outside too.
- The computer's keyboard types into the open field, with Ctrl+V / C / X / A
  and the system clipboard. Sensitive fields are masked, with an eye.
- **F2** and **F3**: lost receipts and a demo QR code.
- `MESHCORE_MAP_DEBUG=1 ./bin/main` follows each step of the map, never
  writing a key.

The simulator uses invented mesh data; the Tab5 never does.
</details>

### Tests

76 tests: model and companion protocol, history, storage, maps, paths,
Bluetooth, each screen at 1280 × 720 and 320 × 480. AddressSanitizer and
UndefinedBehaviorSanitizer run in a separate build folder:

<!-- os -->
<details><summary>🪟 Windows · PowerShell</summary>

```powershell
wsl    # then, in Ubuntu, the commands of the Linux tab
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

### This documentation's pictures

They are drawn by CORE5's own code, set as on the Tab5 (no sweep, no
continuous animation), with the simulator's invented mesh.
`build/tests/capture_docs` records each screen and each animation, then
`scripts/docs_images.py` turns them into the **WebP** pictures and **animated
WebP** of `docs/images/`:

<!-- os -->
<details><summary>🪟 Windows · PowerShell</summary>

```powershell
wsl    # then, in Ubuntu, the commands of the Linux tab
```

</details>
<details><summary>🍎 macOS · Terminal</summary>

```sh
cmake --build build --target capture_docs
build/tests/capture_docs /tmp/core5-docs/fr
CORE5_TEST_LANG=en build/tests/capture_docs /tmp/core5-docs/en
python3 scripts/docs_images.py /tmp/core5-docs
```

</details>
<details><summary>🐧 Linux · bash / fish</summary>

```sh
cmake --build build --target capture_docs
SDL_VIDEODRIVER=dummy build/tests/capture_docs /tmp/core5-docs/fr
CORE5_TEST_LANG=en SDL_VIDEODRIVER=dummy build/tests/capture_docs /tmp/core5-docs/en
python3 scripts/docs_images.py /tmp/core5-docs
```

</details>
<!-- /os -->

The README's animated banner and buttons come from
`scripts/build_readme_hero.py`.

### The firmware

ESP-IDF **v5.5.6**:

<!-- os -->
<details><summary>🪟 Windows · PowerShell</summary>

```powershell
mkdir $HOME\esp; cd $HOME\esp
git clone -b v5.5.6 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf; .\install.ps1 esp32p4
. $HOME\esp\esp-idf\export.ps1      # in each new PowerShell
```

You need Git and Python; otherwise Espressif's installer (ESP-IDF Installation Manager) does it all, version 5.5.6.

</details>
<details><summary>🍎 macOS · Terminal</summary>

```sh
brew install cmake ninja dfu-util ccache python3
mkdir -p ~/esp && cd ~/esp
git clone -b v5.5.6 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf && ./install.sh esp32p4
. ~/esp/esp-idf/export.sh          # in each new terminal
```

</details>
<details><summary>🐧 Linux · bash / fish</summary>

```sh
sudo pacman -S --needed git wget flex bison gperf python cmake ninja ccache dfu-util libusb
mkdir -p ~/esp && cd ~/esp
git clone -b v5.5.6 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf && ./install.sh esp32p4
. ~/esp/esp-idf/export.sh          # in each new terminal (export.fish with Fish)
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
"Offline build" in [FIRMWARE_TAB5.md](docs/FIRMWARE_TAB5.md). For a revision
3.x chip, set `CONFIG_ESP32P4_SELECTS_REV_LESS_V3=n` in
`firmware/sdkconfig.defaults`, delete `firmware/sdkconfig` and rebuild.

A release package holds `bootloader/bootloader.bin`,
`partition_table/partition-table.bin`, `ota_data_initial.bin`,
`core5_tab5.bin`, `flash_args`, the full image (`…-complet.bin`),
`lang/*.lang`, `core5_log.py` and their `SHA256SUMS`. The version shown at
start-up is the Git commit's: build after committing.

**Signing.** The build makes an **unsigned** program: the RSA-3072 private key
stays on the publisher's computer, never in the repository or on the build
machine. `scripts/signer.fish` signs the program with `espsecure sign-data
--version 2`, checks the signature and remakes the full image. No eFuse is
touched (no hardware secure boot): the Tab5 accepts an update signed with the
same key as the running program. An unsigned program works, but refuses every
update over Wi-Fi. Partition table: `firmware/partitions.csv` (two 6 MB slots,
`ota_0` and `ota_1`, automatic return to the previous one if the new one does
not reach the screens).

### Languages and fonts

Every text in the code is in US English, through `_("…")` (or `N_("…")` in a
table). A pack, `lang/<code>.lang`, has a header (`@code`, `@name`,
`@decimal`, `@date`, `@version`, and `@plural none` for a language without
the plural "s", Chinese) and `msgid` / `msgstr` pairs; printf
conversions must stay the same, in the same order. The French, Spanish,
German and Chinese packs are in the firmware too (`tools/i18n/embed.py`). `python3
tools/i18n/check.py` lists what each pack misses. When a version adds texts,
raise `MESHCORE_CORE5_TEXTS_VERSION` in `src/app/meshcore_version.h`.

Fonts are chosen in `src/ui/meshcore_typography.c` only; `src/ui/fonts/` is
generated by the tools of `tools/fonts/` (`generate.py`, `supplement.py` for
accented letters, `large.py` for large text, `cjk.py` for the Chinese
characters of `lang/zh.lang`), never edited by hand. Every colour goes
through `src/ui/meshcore_theme.c`: each file of `src/ui` that writes
`lv_color_hex()` includes `meshcore_theme.h` (the `meshcore_theme_everywhere`
test checks it); the emoji
come from `tools/emoji/generate.py`
([sources and licences](assets/fonts/README.md)).

### This documentation

`DOCUMENTATION.md` and `DOCUMENTATION.fr.md` are its source: keep both
languages with the same sections, in the same order.
`python3 scripts/build_docs_page.py` makes the site (`site/documentation/`),
with its light and dark themes and the Windows / macOS / Linux selector
instead of the folding blocks; the Pages workflow does it on every push to
`main`. Pictures are WebP, animations animated WebP.

## Contributing

- Start from a branch of `dev/core5`; `main` is never changed directly.
- One change at a time, with its tests, no new warning, tests green in both
  builds.
- Note the change in [CHANGELOG.md](CHANGELOG.md) and
  [CHANGELOG.fr.md](CHANGELOG.fr.md), and update this documentation in both
  languages.
- Everything stays compatible with the MeshCore companion protocol.
- No key, password or position in the logs, even partly.

## Credits and licence

- CORE5's original code: **MIT** ([LICENSE](LICENSE)). The 2026 copyright is
  attributed collectively to "MeshCore T5 contributors"; this attribution
  does not name a legal organisation.
- The simulator port comes from
  [lvgl/lv_port_pc_vscode](https://github.com/lvgl/lv_port_pc_vscode) and
  keeps its [MIT notice](licence.txt).
- LVGL, FreeRTOS, ESP-IDF, SDL and the other third-party components keep their
  own licences. The TTFs **and the derived C resources** of Oxanium,
  Rajdhani, D-DIN, Liberation and Noto Color Emoji (the emoji) stay under the
  **SIL Open Font License 1.1** and are not relicensed under MIT ([THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).
- [MeshCore](https://github.com/meshcore-dev/MeshCore), the open LoRa mesh
  CORE5 talks to. Map data © OpenStreetMap contributors; CARTO and Geoapify
  tiles under their own terms.
- The pictures of the Unit C6L and the GPS module are M5Stack's; the
  antenna's, its seller's; the SMA adapter's, its seller's (BEVOTOP); the mounting's, Pierre's.
- The documentation site's style comes from the
  [MeshCore C6L web flasher](https://pierre747.github.io/meshcore-m5stack-unit-c6l/),
  icons [Lucide](https://lucide.dev) (ISC).

<sub>Independent community project, not affiliated with MeshCore, M5Stack or
Espressif.</sub>
