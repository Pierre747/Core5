# Changelog

[Français](CHANGELOG.fr.md) · **English**

Every CORE5 version for the M5Stack Tab5, newest first. **Major** lists what
a user notices; **Minor** lists small changes, fixes and what only shows in
the serial log. Versions up to 0.9.19 were beta packages shared for testing;
the first public GitHub Release is 0.9.20.

Format inspired by [Keep a Changelog](https://keepachangelog.com/). The
detailed technical notes (in French) are in
[docs/FIRMWARE_TAB5.md](docs/FIRMWARE_TAB5.md).

## 1.3.0 — 2027-01-02 (stable)

The third stable version. It brings together everything 1.1.1 to 1.2.2
added since the last stable version (1.1.0), with no change in behaviour
from 1.2.2.

### Major
- **Remote repeater administration**: a repeater's sheet › **ADMIN**.
  Version, neighbours (name, how long ago, SNR), clock and setting it,
  advert, name, transmit power, advert interval, restart, and a **console**
  for any MeshCore command (1.2.0).
- **Admin passwords remembered per repeater**, encrypted for this Tab5 like
  the Wi-Fi passwords, with or without a microSD (1.2.0).
- **Antenna pointing**: a repeater's sheet › **AIM**, the SNR both ways every
  3 to 5 s, the best, the RSSI, the last 40 measures and a beep that gets
  higher as the link improves (1.2.1).
- **Share a position**: the message field's **📍** key adds your position
  (GPS, fixed or pointed, never the approximate Internet one); **ON THE MAP**
  under every message with coordinates, with the sender's name and the
  distance (1.2.2).
- **Weak power** (issues #8 and #9): quick charge off until a real battery is
  seen, a gentle start after a brown-out (screen limited, Wi-Fi delayed or
  off), and brown-outs and USB restarts from a weak port no longer count as
  failed starts: no more loops, no more forced return to older settings
  (1.1.1 to 1.1.6).
- **Backlight down to 1 %**, a bigger slider with **−** and **+** (1.1.4,
  1.1.5). On some screens (ST7121) the light does not go below about 25 %:
  the documentation says so (1.1.8).
- **Update page**: SEARCH and INSTALL side by side, away from the switches
  (1.1.6).

### Minor
- In NEIGHBOURS, a neighbour heard more than a month ago shows "long ago (or
  its clock changed)" (1.2.1).
- Logbook: screen brown-outs, USB log not read, missed frames and screen link
  errors, with the time (1.1.2 to 1.1.8).
- Documentation: an LED USB cable jams the radio, use a plain data cable
  (issue #9); troubleshooting entries "Power too weak", cyan flash and "The
  radio hardly receives anything".
- README: the new features, German and Chinese; thanks to ArtGateOne.
- Language packs 1.3.0 (French, Spanish, German, Chinese), complete and built
  in.

## 1.2.2 — 2027-01-02 (beta)

### Major
- **Share a position**: a **📍** key beside the message field puts your
  position into the message (`44.49850 N, 0.16600 E`): the GPS fix, the
  fixed position or the point touched on the map, never the approximate
  Internet one. No microSD needed.
- **ON THE MAP** under every message with coordinates in it (decimal degrees,
  from CORE5 or any MeshCore app): one touch shows the point on the
  map, with the sender's name, a line from you and the distance.

### Minor
- Map: opening a path or a position while the keyboard was up could land on
  a wrong page; the keyboard now closes first.
- Language packs 1.2.2, documentation pictures: position sharing.

## 1.2.1 — 2027-01-02 (beta)

### Major
- **Antenna pointing**: a repeater's sheet › **AIM**. One measure every 3
  to 5 s (trace-route): the SNR it hears you with and the one you hear it
  with, big and coloured, the best of each direction, the RSSI of the answer,
  the last 40 measures as bars, and a beep per measure, higher as the link
  gets better (BEEP turns it off). No microSD needed.

### Minor
- Administration: in NEIGHBOURS, a neighbour "heard" more than a month ago
  shows "long ago (or its clock changed)" instead of a false "46 days ago"
  (the repeater's clock set afterwards skews its age).
- Repeater sheet: short **ADMIN** and **AIM** buttons, so they fit on two
  lines even 1024 px wide.
- Language packs 1.2.1, documentation picture: antenna pointing.

## 1.2.0 — 2027-01-01 (beta)

### Major
- **Remote administration of repeaters**: a repeater's sheet ›
  **ADMINISTRATION**. Log in with its admin password, then in one touch:
  version, neighbours (by name, how long ago and their SNR), clock and
  clock sync, advert, name, transmit power, advert interval, reboot (two
  touches) and log out. No microSD needed.
- **Console**: any command of the MeshCore repeater, the last 16 with their
  answers, and ↑ to recall the earlier ones.
- **Admin passwords remembered per repeater**, encrypted for this Tab5 like
  the Wi-Fi passwords (`core5/admin.bin`, microSD or Tab5 memory), 16
  repeaters at most; **FORGET** erases one, a refused password is forgotten
  by itself.

### Minor
- A password giving guest rights only is reported as such (the radio says
  whether the login is an admin's).
- Console answers never go to the conversations.
- The emergency wipe also removes `core5/admin.bin`.
- Documentation: an LED cable between the Tab5 and a USB companion jams the
  radio (issue #9, thanks ArtGateOne); use a plain data cable. New
  troubleshooting entry: "The radio hardly receives anything".
- The administration sheet is built only when first opened (memory).
- Language packs 1.2.0; the simulator has a repeater console for testing.
- Documentation pictures: administration login and console.

## 1.1.8 — 2027-01-01 (beta)

### Major
- **Backlight test removed** from Options › Diagnostics: it gave its answer.
  On Pierre's ST7121 the light stops dropping below about 25 %, at 200 Hz,
  1 kHz, 5 kHz and 20 kHz alike: the screen's LED driver keeps a minimum
  current. The PWM stays at 5 kHz (as M5Stack's BSP) and the slider at
  1–100 % for the screens that follow it; the documentation says so, and
  points to night vision for the night.

### Minor
- Kept from 1.1.7: display underruns (the blue-cyan flash) and the USB log
  going unread in the logbook, with the time, until the cyan flash after
  SEND OVER USB is understood.
- Language packs back to the 1.1.3 texts (the test's texts gone).

## 1.1.7 — 2027-01-01 (beta, diagnostic)

### Major
- **Backlight test** in Options › Diagnostics: a light screen at full
  brightness, then 1 % with the backlight PWM at 200 Hz, 1 kHz, 5 kHz (the
  usual one) and 20 kHz, 6 s each, to find the frequency the screen really
  follows (Pierre's ST7121: 1 % looks barely darker than 100 %). A touch
  stops it. No microSD needed.

### Minor
- Display underruns (the blue-cyan flash) go into the logbook with the time,
  not only into the USB log: Pierre sees the flash on the clock screensaver
  only after SEND OVER USB, when nothing reads the USB log any more.
- The logbook notes when the computer stops reading the USB log, and when it
  reads it again.
- Language packs 1.1.7 (the backlight test).
- Documentation pictures updated.

## 1.1.6 — 2027-01-01 (beta)

### Major
- **A computer port that drops the USB link at every start no longer sends
  the Tab5 round in circles** (issue #9): in ArtGateOne's 1.1.5 log, with a
  companion on the USB-A port, the Tab5 restarted through USB about 9 s into
  each start, without a single brown-out, so 1.1.5 counted no power drop:
  four "failed" starts, back to 1.1.3, then again and again. A USB restart
  that ends a start before it was good (its first 30 s) now counts as a
  power drop: the next start waits for the radio before Wi-Fi, the one
  after keeps Wi-Fi off, and the settings and the program stay. A USB
  restart once the Tab5 runs well (the log tool) changes nothing.
- **Update page easier to use**: Options › Update and about shows the
  version on the left and **SEARCH** and **INSTALL** side by side on the
  right, 56 px tall (they were stacked under the text, right above the
  switches). **Check for updates automatically** and **Offer beta versions
  too** sit further down, after a line, with more room between them, so a
  finger reaching for INSTALL no longer lands on a switch. On a 320×480
  screen the buttons go under the text.

### Minor
- Documentation pictures updated.

## 1.1.5 — 2027-01-01 (beta)

### Major
- **A weak computer port no longer sends the Tab5 into a loop** (issue #9):
  when the port drops the USB link before the brown-out detector trips, the
  chip restarts through USB. Such a restart during a run of brown-outs now
  counts as one more brown-out: the next start keeps Wi-Fi off, the banner
  says so, and these restarts no longer put the last good settings back or
  go back to the previous program (ArtGateOne's 1.1.3 log: back to 1.1.2
  after four). A USB restart after a good start (the log tool) changes
  nothing.
- **Backlight easier to set**: a longer slider with a 44 px knob and a wide
  touch margin, **−** and **+** buttons for exact steps (1 % under 10 %,
  5 % above), and more room around the row. The volume slider gets the same
  knob.

### Minor
- The ESP32-C6 (Wi-Fi) is powered early only when no brown-out is being
  counted (after the start guard, not before).
- Documentation pictures updated.

## 1.1.4 — 2027-01-01 (beta)

### Major
- **Backlight down to 1 %** (issue #8): Options › Screen and lock, by 1 %
  under 10 % and by 5 % above (10 % was the lowest before). The lowest values
  save the most power, useful without the battery; the screensaver stays at
  10 %, or lower when the setting is lower.

### Minor
- README: thanks to ArtGateOne, the first tester of CORE5.

## 1.1.3 — 2027-01-01 (beta)

A careful start after a brown-out (issues #8 and #9).

### Major
- **After a brown-out, CORE5 starts gently**: for that session the screen is
  at most at 30 % (moving the brightness lifts the limit) and Wi-Fi starts
  once the radio is ready, not at the same moment. After two brown-outs in a
  row, Wi-Fi stays off for the session: the Wi-Fi switch in Options starts
  it. The "Power too weak" banner says which. A normal start changes nothing.
- **Brown-outs no longer count as failed starts**: before, two brown-outs in
  a row put back the settings of the last good start (the theme just chosen
  was lost) and four went back to the previous program.

### Minor
- After a brown-out, the ESP32-C6 (Wi-Fi) is no longer powered at the very
  start.
- The logbook (WRITE THE LOGS) keeps the panel's missing frames and link
  errors too, with the time: the cyan flash may come only when no computer
  reads the serial log.
- Language packs 1.1.3 (French, Spanish, German, Chinese): the new banners.

## 1.1.2 — 2027-01-01 (beta)

A diagnostic version: nothing changes in use.

### Minor
- Serial log, to catch a rare half-second cyan flash of the whole screen
  (Pierre's Tab5, ST7121, at the CLOCK screensaver's change of minute), which
  left no trace in the log until now:
  - `panel: no frame for N ms (about HH:MM:SS…)` when the panel goes more
    than 50 ms without a frame (about 17 ms normally);
  - `panel link (MIPI-DSI) errors …` when the link to the screen reports an
    error (checked every second);
  - `screensaver minute (about HH:MM:SS): drawn in N ms…` for each new minute
    of the screensaver;
  - `panel: N frames/s sent, longest interval N ms, link errors N` once a
    minute.
- Documentation: a troubleshooting entry for a cyan flash.

## 1.1.1 — 2027-01-01 (beta)

Power fixes for a Tab5 without its battery (issue #9).

### Major
- **Quick charge stays off until a real battery is seen.** Without a
  battery, the Tab5's charger keeps looking for one, and the quick-charge
  handshake with a USB-A adapter could make the supply drop: the Tab5
  restarted on brown-outs, after a theme change or an update. Quick charge is
  now allowed only once a battery has been present for a minute without a
  break, off again as soon as it goes, and off for the whole run after a
  brown-out. The battery still charges, at the plain 5 V rate until then.

### Minor
- The "Power too weak" banner after a brown-out no longer beeps (the
  speaker's current peak made a weak supply drop once more); the "Safe start"
  note is silent too when the failed starts were brown-outs.
- Serial log: `quick charge allowed (a pack for a minute)`, `quick charge off
  (no pack)`, `quick charge off for this run: it began after a brown-out`.
- Documentation: a troubleshooting entry for "Power too weak".

## 1.1.0 — 2027-01-01 (stable)

The second stable version. It brings together everything 1.0.1 to 1.0.12
added since the last stable version (1.0.0), with no change in behaviour from
1.0.12.

### Major
- **Themes**: VIOLET, AMBER, GLACIER and DAY (light, for full sun), with a
  light map in the DAY theme (1.0.7 to 1.0.11).
- **Night vision** readable on every theme, and **automatic** as an option:
  at set hours or from sunset to sunrise (1.0.9 to 1.0.12).
- **Languages**: German and Chinese besides French, Spanish and English; the
  3,000 common Chinese characters to download (1.0.7, 1.0.9).
- **Screensavers**: CLOCK, RADAR and WATCH BOARD (1.0.9).
- **Map**: smoother under the finger, no more PPA stalls on the ST7121 and
  ST7123 screens (1.0.8, 1.0.9).
- **Messages**: Reply to a channel or room message (issue #7, 1.0.4); QR code
  reader repaired and safe (1.0.5, 1.0.6).
- **Right time from the start** with the right time zone (issue #8, 1.0.8).
- **Tab5 memory**: fewer writes, and repaired by itself when lost pieces fill
  it (issue #6, 1.0.1, 1.0.3).
- **Language packs 1.1.0** (French, Spanish, German, Chinese), complete and
  built into the firmware.

### Minor
- Arrows, superscript and subscript digits in names (issue #5); a "Power too
  weak" banner after a voltage drop; the language button greyed "UP TO DATE";
  Options in the left rail goes back to the tiles.

## 1.0.12 — 2027-01-01

### Major
- **Automatic night vision**, an option (OFF by default) in Options › Screen
  and lock: HOURS (21:00 to 07:00 to begin with, set by the half hour) or SUN
  (from sunset to sunrise, worked out from the Tab5's position and the date).
  The quick button still switches it by hand until the next turn. No microSD
  needed.
- **Chosen buttons readable in night vision over the DAY theme**: the blue
  fill of a chosen button (QWERTY, Français…) stays dark under its bright
  text, instead of pink on red (photo of the 01/01).
- **Options in the left rail** goes back to the tiles from any Options page,
  as ‹ OPTIONS does.

### Minor
- RADAR screensaver: a name that would cover another is left out (its dot
  stays).
- Documentation: new pictures (RADAR and WATCH BOARD screensavers, Keyboard
  and language, night vision in violet and in day), in French and English.

## 1.0.11 — 2027-01-01

### Major
- **Map in the DAY theme, sharp in night vision**: instead of switching to
  Positron (whose white roads on a light ground vanished once turned over,
  photo of the 01/01), the chosen dark map is lightened tile by tile: light
  ground, dark roads and text. Night vision, which turns the DAY theme over,
  gives back exactly the dark map in red. No microSD needed.
- **Night vision in the DAY theme, icons and radar**: the DAY theme's
  coloured inks (cyan, amber, green: the icons of Position, Wi-Fi, Date and
  time, LoRa radio, and the radar) count their colour as ink and come out as
  bright as on a dark theme; greys are left alone.

## 1.0.10 — 2027-01-01

### Major
- **Night vision with the DAY theme, readable**: the brightness used is the
  one the eye sees, and a curve of its own lifts the middle tones. The grey
  subtitles, card borders and accents (blue in DAY) no longer fade out; it
  now looks like a dark theme in night vision (photos of the 01/01). No
  microSD needed.
- **Map in the DAY theme**: a chosen dark map (CARTO Dark Matter, Geoapify
  Dark Matter, OpenStreetMap dark) shows as its light version. In night
  vision this gives a dark map with red lines instead of a large orange area.
  Your choice stays saved for the dark themes.

## 1.0.9 — 2027-01-01

### Major
- **Full Chinese characters**: Options › Keyboard and language › GET CHINESE
  CHARACTERS downloads the 3,000 common characters that were missing (about
  0.9 MB, in `core5/fonts`), for names and messages received in Chinese;
  used after a restart. Wi-Fi needed, no microSD (without a card, the file
  goes to the Tab5's memory).
- **Screensaver, two more styles**: RADAR (a slow sweep over the nodes
  heard) and WATCH BOARD (the time and a short log: messages, nodes, the last
  one heard, radio, battery), next to CLOCK, in Options › Screen and lock. No
  microSD needed.
- **Light maps**: CARTO Positron and Geoapify Positron, the light versions of
  Dark Matter. With the DAY theme, the default map shows light (a chosen
  basemap stays as chosen).
- **Night vision with the DAY theme**: the filter first turns the brightness
  over, the light ground goes black and the text bright red, instead of a
  large glaring red area (ArtGateOne's feedback, issue #8). No microSD needed.
- **Smoother map**: while a finger drags or pinches the map, the edge fades
  and the acquisition sequence wait; they come back as soon as it lifts.

### Minor
- Language update button greyed and "UP TO DATE" when the pack in use already
  has this version's texts; active only when there is something to fetch.
- **Power too weak**: after a restart caused by a voltage drop (no battery,
  on a computer's USB port), a banner says so and suggests a wall charger or
  the battery.
- Superscript digits (⁰, ⁴ to ⁹) in node names instead of an empty box
  (ArtGateOne's log, issue #8): a subset of Source Sans 3 (OFL) in
  `assets/fonts/source-sans-3/`.
- DAY theme: the names of the nodes on the Home radar keep their full ink
  (those without a position were too pale).
- Map log: the number of passes drawn without the fades.

## 1.0.8 — 2027-01-01

### Major
- **Right time from the start (issue #8)**: the time zone only reached the
  clock at the first change of a setting; until then the time shown was
  UTC, an hour early in France or Poland in winter. It is now applied at
  start and on every change, whether the time is automatic or set by hand.
  No microSD needed.
- **Safer drawing on the Map page**: very thin areas (under 16 pixels) and
  those the PPA handles badly (DIG-734) are turned by the CPU, no longer by
  the PPA. Those were the transfers lost on the ST7121 and ST7123 screens,
  which then left the PPA stuck.

### Minor
- DAY theme: the small grey labels (Home, map) are darker, to read on the
  light ground.
- Log: "display: N thin area(s) turned by the CPU" when thin areas were
  kept from the PPA.
- Documentation: new pictures (Theme in Options › Screen and lock, the four
  themes side by side), in French and English.

## 1.0.7 — 2027-01-01

### Major
- **Themes**: Options › Screen and lock › Theme, a choice of **VIOLET** (the
  original colours), **AMBER** (amber on warm black), **GLACIER** (glacier
  blue and mint) or **DAY** (light, to read in full sun). The new theme
  applies after RESTART. Night vision becomes a setting of its own (NORMAL /
  NIGHT VISION), over any theme. No microSD needed.
- **German**: the whole interface in German, built into the firmware (chosen
  in the welcome assistant or Options › Keyboard and language). No microSD
  needed.
- **Chinese**: the whole interface in Simplified Chinese, with its
  characters (Noto Sans CJK SC reduced to those of the interface), built into
  the firmware. No microSD needed. A name or message received in Chinese
  shows only those characters for now.

### Minor
- The colours of every screen go through one place (`meshcore_theme.c`),
  checked by a test.
- A language pack can say `@plural none`: no English plural "s" stuck to a
  word any more (Chinese).
- Options › Storage: no more "networkx" in English; French now says "points
  d’accès Wi-Fi".
- Firmware: about 0.95 MB free out of 6 (15 %).

## 1.0.6 — 2026-12-31

### Major
- **QR reader: no more restart when a code is read.** Decoding a QR code
  takes about 9 KB of stack, and the camera task had only 8: the first code
  read overflowed it (cyan screen, then a restart). It now has 24, taken from
  the PSRAM.
- **Invalid QR code**: the reader only accepts the MeshCore links of a
  contact or a channel; for any other code (text, website, unreadable code,
  binary or too long content) it shows "Invalid QR code" and keeps aiming.
  Nothing is added before you confirm. No microSD needed.

### Minor
- Stricter MeshCore links: a name with a control character (line break,
  escape) or a parameter given twice is refused.
- Log: a QR code's content is never written there, only "contact",
  "channel" or "invalid", at most once every 5 seconds.

## 1.0.5 — 2026-12-31

### Major
- **QR reader fixed**: it stayed black. The camera was found, but no room was
  left to register it among the Tab5's file systems (8 slots, all taken with
  the microSD, the internal storage, the serial links and the network). CORE5
  now allows 16. No microSD needed.

### Minor
- Log: when the camera cannot start for lack of room, the log says so and
  lists the registered file systems.
- `core5_log.py` on Linux and macOS: opening the port no longer restarts the
  Tab5 with `--no-reset` (DTR went low before RTS, which asks for a restart;
  a 4-hour run on battery was cut that way).

## 1.0.4 — 2026-12-31

### Major
- **Reply** to a message (issue #7): a long press on a message received in a
  channel or a room offers **Reply**, which puts the sender's `@[name]` at the
  start of the message and opens the keyboard, as the MeshCore apps do. No
  microSD needed.

## 1.0.3 — 2026-12-30

### Major
- The Tab5's internal memory repaired by itself (issue #6): when more than
  1 MB of it is taken by pieces no file uses (2.4 MB on ArtGateOne's Tab5,
  left by the forced restarts of 0.9.52), CORE5 keeps the files in memory,
  copies them to the microSD card first when there is one
  (`core5/backup/internal-repair`), formats the internal memory and puts the
  files back. Map tiles are not put back (they come back from the Internet).
  Works without a microSD card too.
- Arrows in names and messages (← ↑ → ↓ ↔ ↕ ⇔): `2192` was missing in
  ArtGateOne's 1.0.2 log (issue #5). No microSD needed.

## 1.0.2 — 2026-12-30

### Major
- Superscript and subscript digits in names and messages (⁴ ⁵ ⁶ ⁷ ⁸ ⁹ ⁿ, ₀ to ₉):
  they were missing in a name on the Kraków mesh (issue #5). No microSD needed.

### Minor
- Log: a line break, an emoji joiner or a variation selector is no longer
  reported as `text: no glyph for …` (only characters meant to be seen
  count). A name with damaged bytes (broken UTF-8), shown with a box, is now
  reported as `FFFD`.
- Log: the internal memory details (`internal storage: …`) really show with a
  microSD card in; 1.0.1 asked too early and said nothing.

## 1.0.1 — 2026-12-30

### Minor
- Wear of the Tab5's memory (issue #6): what CORE5 learns about nodes and the
  list of nodes already announced are written at most every **10 minutes**
  (instead of 30 s), and before each restart. A power cut loses at most 10
  minutes of it, which the next adverts bring back. No microSD needed.
- Serial log: the characters no font can draw are listed, each once
  (`text: no glyph for …`), to complete the fonts from the names really
  received (issue #5).
- Serial log: the Tab5's memory more than half full is detailed at start even
  with a microSD, folder by folder, with the room no file takes (issue #6:
  1 MB free out of 4).

## 1.0.0 — 2026-12-29 (stable)

CORE5's first complete version. It brings together everything versions
0.9.44 to 0.9.54 added since the last stable one (0.9.43), with no change in
behaviour from 0.9.54.

### Major
- **What 1.0 brings since 0.9.43**: message info, names given to nodes, quick
  replies (0.9.44); a message's path on the map, even without GPS (0.9.46 to
  0.9.48); everything DISCOVER learns about repeaters (0.9.49, 0.9.50); the
  Tab5's clock, GPS found by themselves and CORE5 without a microSD (0.9.51);
  reliable USB companions (0.9.52); no more freeze without a microSD on a busy
  mesh, Unit GPS on the Grove port, 1,407 emoji and 259 flags, the letters of
  all Europe (0.9.53); accents on a long press of the keyboard (0.9.54).
- **Language packs 1.0.0** (French, Spanish): up to date with every text,
  built into the firmware. An older pack left on the microSD is replaced by
  the firmware's own by itself; Options › Keyboard and language says so, and
  **UPDATE** writes it again on the card.

### Minor
- Documentation reread in English and French for 1.0: without a microSD
  (small offline map), GPS on the Grove port, USB boards checked, scripts,
  font and emoji licences, `core5_log.py --sd` commands for the three systems.

## 0.9.54 — 2026-12-29

### Major
- **Accents on the keyboard**: a long press on a letter shows its accented
  forms above the finger, as on a phone (à â á ä ã å æ ā ă ą for a, ł ĺ ļ ľ ŀ
  for l, ß ś š ş ŝ ș for s…), in lower and upper case; touching one replaces
  the letter typed, touching beside keeps it. Also ¿ ! ¡ on ?, … · on the
  full stop, « » “ ” on the apostrophe.
- Fonts: all of Latin Extended-A too (Czech, Slovak, Hungarian, Romanian,
  Turkish, Croatian, Baltic languages…), and Romanian Ș ș Ț ț; what Rajdhani
  and Oxanium lack is drawn with Liberation Sans.

Both work without a microSD card.

## 0.9.53 — 2026-12-29

### Major
- Polish letters: ą ć ę ł ń ś ź ż and their capitals now show in messages,
  names and menus, in normal and large text (issue #5). Only the big home
  figure and the logo, in D-DIN, lack them (the font has none). Built in, no
  microSD needed.
- Emoji (issue #5): about 1,400 colour emoji instead of 172, and the 259
  country flags (two regional indicators, 🇵🇱), in messages, names and
  channels; the keyboard grows from 172 to 363 emoji (animals, plants, food,
  weather, places, symbols). Images packed (64-colour palette) and unpacked
  into the PSRAM the first time they show: the firmware is **smaller** than
  before (24% free instead of 20%). The keycap mark (1️⃣ → 1), tags and skin
  tones take no room any more. No microSD needed.
- Letters: all of Latin-1 besides Polish (² ³ ½ ß å ø õ © £…); the ones
  Rajdhani lacks (² ³ ¹ ½ µ…) are drawn with Oxanium. No microSD needed.
- A Tab5 without a microSD card froze, then restarted, on a busy mesh (issue
  #6): what CORE5 learns about nodes (`nodes.txt`) and the list of nodes
  already announced are written to the Tab5's memory at most every 30 s, no
  longer for each node received. With hundreds of contacts (Krakow), the
  screen never got its turn, the start guard restarted the Tab5 and, on the
  second try, put the default settings back (welcome screen at every start,
  settings lost). The serial log now reports a radio-link pass longer than
  0.5 s.
- Map cache in the Tab5's memory (no microSD): 0.9.51 and 0.9.52 actually
  kept no tile there (the 32 MB reserve meant for a card was larger than that
  4 MB memory). It now keeps 1 MB free for the settings, counts what files
  really take (at least 4 KB each, 4 KB per folder) and removes emptied
  folders. At start, a memory more than half full is detailed in the serial
  log.
- Unit GPS on the Grove port (issue #4): CORE5 listens on the white wire
  (G54), the one an M5Stack Unit GPS sends on, and the radio link leaves both
  wires of the port to the GPS while it runs over USB or Bluetooth. In
  AUTOMATIC, a GPS found on the Grove port keeps the port. Both work without
  a microSD card.

### Minor
- Documentation: for a USB companion, a plain data cable, no LED nor
  charge-only cable (issue #2: an LED cable broke the link).

## 0.9.52 — 2026-12-27

### Minor
- **USB companions (issue #2, continued)**: a failed USB transfer (cable or
  USB-A port power) is now only a log line; the board is reopened only if the
  companion really stops answering. 0.9.51 reopened it on every error, which
  cut the link every second on a noisy cable.
- GPS: no more "GPIO 6 is not usable" warning at each search round.

## 0.9.51 — 2026-12-27

### Major
- **The right time from power-on.** CORE5 uses the Tab5's clock (RX8130CE),
  which keeps running while the Tab5 is off: read at start-up, set at each
  trusted time (GPS, network), kept in UTC. A time set by hand is kept there
  but never handed to the radio as trusted. No microSD needed.
- **Without a microSD, nearly everything.** A small offline map (about 1.5 MB
  of the tiles looked at) in the Tab5 memory; the logs too (the 3 latest
  kept); and **SEND OVER USB** for backups, an exact copy on the computer
  with `core5_log.py --sd`. New documentation section: "Without a microSD
  card".
- **More GPS found by themselves.** CORE5 looks for the GPS on the M5-Bus
  then on the Grove port, at 115,200, 38,400 and 9,600 baud, and keeps the
  first one that talks: Module GNSS M135, Module GPS M003 and COMX GPS, Unit
  GPS v1.1, Unit GPS SMA and Unit GPS join the GPS v2 module. If the GPS goes
  quiet for more than 10 s, the search starts again. No microSD card needed.

### Minor
- **USB companions (issue #2, Xiao S3 Wio)**: the contact list a USB
  companion sends in one go is no longer lost (8 KB buffer raised to 256 KB);
  a companion that answered is never called "hardware not compatible" again;
  after a USB error, the board is closed and opened again instead of staying
  silent.
- `core5_log.py` no longer restarts the Tab5 when it opens the USB port: with
  `--no-reset`, the log really starts where you are.
- CORE5's M5Burner link changed: https://burner.m5stack.com/JJ82DR (README and
  documentation).
- Repeater sheet: a clock not set yet is said so, with the date it believes
  (instead of "behind by 947 d").
- Serial log: `GPS found on … at … bauds`, `GPS silent … looking for it
  again`, `no GPS heard on the M5-Bus nor the Grove port`.

## 0.9.50 — 2026-12-18

Release candidate: 0.9.49 plus two small fixes seen on the Tab5.

### Minor
- Inquiry after DISCOVER: a guest session already open (a status just
  asked by you) counts as accepted; the log said "guest not tried" though
  status, firmware and neighbours came.
- Serial log: the clock answer of each node asked (`clock +7 s from ours`).

## 0.9.49 — 2026-12-18

### Major
- **DISCOVER learns everything a repeater gives** (asked on the Tab5,
  18/12). After each DISCOVER, every node that answered is asked, one by
  one: your radio's record (name, advertised position, route) and advert
  cache (last advert, hops), then on air, zero hop: its owner and clock
  (anonymous), a guest login, its status (battery, uptime, noise, packets,
  airtime, last SNR), firmware and neighbours with their SNR. Shown in its
  sheet; the Contacts line says "asking them: 2/3".
- **Positions taken from every advert**: an advert of a known node used to
  update only its name; its record is now read whole, position, type and
  route included. This is what left repeaters without a place in a path.
- **Kept in the Tab5's memory** (`core5/config/nodes.txt`, with or without a
  microSD): a repeater seen before keeps its name and place on the map and
  in paths after a restart, before its next advert. 64 at most, the oldest
  leave first; people's positions are not kept; the emergency wipe erases it.

### Minor
- DISCOVER asks for whole public keys (8-byte prefixes before).
- An anonymous request to a node the radio does not keep makes it a contact
  of the radio until its restart (MeshCore's own behaviour, not saved): its
  next advert then brings its position.
- Serial log: one line per step (`inquiry 86FE2E: owner answers…`,
  `guest login refused`, `hears 7 node(s)`), a summary per node,
  `node … placed at …` when an advert moves a node.
- Tests: the whole inquiry against a fake radio following MyMesh.cpp
  (refused login, nodes that never answer), the file read back field by
  field, paths placed from kept positions, the sheet's text.

## 0.9.48 — 2026-12-18

### Major
- **Path on the map from your Internet position**: without GPS, a fixed or
  pointed position, or a position advertised by your radio, the route now
  starts from the approximate position of your Internet address, as a
  dashed line, when it is within 150 km of the route's first point. Farther
  (a Starlink address in Paris), no line, and the map says how many
  kilometres off it is (tried on the Tab5, 18/12: no line at all). Works
  without a microSD.

### Minor
- Serial log: `position pointed on the map` and `pointed position removed`
  are written whatever the trace setting.
- Tests: the dashed line is checked pixel by pixel (dashes and gaps), and
  the "too far" note with a point 500 km away.

## 0.9.47 — 2026-12-18

### Major
- **Remove a pointed position**: touch its marker on the map (without GPS,
  a touch elsewhere still moves it). Its card POINTED POSITION • WGS84 gives
  its coordinates, COPY and **REMOVE**: your position goes back to the GPS,
  the fixed position or the approximate one from your Internet address
  (asked on the Tab5, 18/12). Works without a microSD.
- **Screensaver: no more white flash at each minute** (seen on the Tab5,
  18/12). LVGL kept drawing the app hidden beneath (the map and its tiles
  too) each time the clock changed; while the screensaver, the black screen
  or the lock covers everything, the app is now left out of the drawing and
  comes back in one pass when you wake it.

### Minor
- Serial log: `pointed position removed` (in 0.9.47 only with the trace on, which the Tab5 does not have: written whatever the setting from the next version).
- Test: under the sleep screen and the lock, the app is not drawn; it is
  again once uncovered (`test_meshcore_device_ui`, on a display that
  renders).
- Test: the card is opened with a finger and its button is checked within
  reach (`test_meshcore_map`).

## 0.9.46 — 2026-12-18

### Major
- **Path on the map**:
  - for a received message, the menu now gives the same route as its Info:
    from the repeaters to the sender, the sender at the end when it
    advertises its position. Before, the repeaters came in the packet's
    order and without the sender;
  - without GPS or a fixed position, the route starts from the last
    position your radio advertised. The approximate Internet position is
    never used: a Starlink connection places it in Paris. When none is
    known, the map says so ("Your position is unknown…") instead of a lone
    repeater with no line (tried on the Tab5, 18/12).

## 0.9.45 — 2026-12-18

### Major
- **Message menu fixed**: in 0.9.44, once the quick replies' list had been
  opened, a message's menu (Info, Delete, Resend, Path on the map) showed
  but no longer answered a finger. The backdrop that closes the list stayed
  in front of it (tried on the Tab5, 18/12).

### Minor
- **Battery**: at start with the cable in, the charger takes a few seconds
  to begin; CORE5 took those seconds (8.15 V, no current) for a full pack
  and showed 100 % instead of 87 %. "Full" now counts only after 2 minutes
  in that state.
- Tests: every button added in 0.9.44 (message menu, Info, RENAME, quick
  replies and their Options section) is checked as a finger would touch
  it, not only by a simulated click.

## 0.9.44 — 2026-12-18

### Major
- **Message info**: a long press on any message (DM, room, channel)
  offers **Info**: who sent it, when it was sent and received, its state,
  its route (direct or flood, and how many repeaters), its signal (SNR and
  RSSI), how many times the radio heard it, and **the repeaters it came
  through**, named when known. **PATH ON THE MAP** draws them on the map,
  **TRACE-ROUTE** traces the route to the sender. These radio details stay
  in RAM: they are not kept after a restart.
- **Rename a contact or a repeater**: RENAME in its sheet. The chosen name
  comes before the owner's everywhere (Contacts, Messages, map, Home,
  banners, trace-route, paths), even when the owner changes theirs; the
  advertised name stays shown in small and the search finds both.
  **ADVERTISED NAME** goes back to it. Nothing is sent on the air:
  MeshCore rewrites a contact's name at each of its adverts, so CORE5
  keeps it itself, by public key (`core5/config/names.txt`, on the microSD
  or in the Tab5 memory), and in backups.
- **Nodes get their names**: a known node shown as "Repeater 86FE2E" after
  a DISCOVER takes its name at its next advert (CORE5 reads again the
  record the radio keeps up to date). A node renamed by its owner is
  renamed in CORE5 too, conversation titles included.
- **Quick replies**: up to 10 sentences, offered by the ⚡ button beside the
  message field. One touch puts it into the field, to complete or to send
  as it is. Set in Options › Keyboard and language › Quick replies
  (change, move up, remove, ADD, EXAMPLES). Kept with or without a
  microSD, and in backups.
- **Night vision fixed**: every colour becomes a red of its brightness. The
  cyan of the Options tiles, the icons and the bars no longer turn grey.

### Minor
- Serial log: "MeshCore: node XXXXXX now named "…" (radio's contacts)" when
  a node gets or changes its name; "night vision: N ms/s" in the
  performance line.
- A node's sheet scrolls when taller than the screen (trace-route,
  advertised name, buttons on two lines).
- The PIN note no longer says it is lost without a card (kept in the Tab5
  memory since 0.9.11).
- The emergency wipe also forgets the names given and the quick replies.
- Battery curve test: it compared a structure's padding bytes too, which
  differ from one build to another (failed on some machines). They are now
  zeroed and the test compares field by field.
- `MESHCORE_CORE5_VERSION_PATCH` had stayed at 41; a test now checks it
  follows the version.

## 0.9.43 — 2026-12-18 (stable)

The first **stable** version: 3 hours of endurance on the Tab5 without a
crash or a memory leak (18/12); it becomes the recommended version,
on M5Burner too.

### Major
- **CORE5 is open to every MeshCore companion**, no longer only the Unit
  C6L: a RAK, Heltec, LilyGO, Seeed… companion with the **USB** firmware on
  the USB-A port, or with the **Bluetooth** firmware (searched and paired
  with its PIN on the Tab5), or the Unit C6L on the Grove port. (Built from
  0.9.35 to 0.9.41: USB-to-serial chips, Bluetooth, the RADIO window, the
  welcome assistant.)
- **1.0 candidate**: nothing new on screen; the last details before 1.0.
- The way to 1.0 checked: a stable **v1.0.0** is offered to a 0.9.43 with
  or without the betas, and a 1.0.0 is up to date with it. The tag must
  have three numbers ("v1.0.0"; "v1.0" is not a version and would never be
  offered).

### Minor
- Serial log: the start line no longer says "bêta" and names the three
  ways to the radio: "CORE5 0.9.43 (MeshCore par un compagnon USB,
  Bluetooth ou le Unit C6L, Wi-Fi par l'ESP32-C6)".
- core5_log.py: an **endurance** part in the summary (how long the last
  start ran; internal RAM free at first, at the end and lowest; PSRAM;
  the trend over the run, "steady" or "down by about … KB"); a warning
  when several Espressif devices are plugged into the PC (a C6L and the
  Tab5 share the same ids).
- **Documentation and README redone** (FR/EN): every screen captured again
  from CORE5's own code, in WebP, with animated WebP (start-up, welcome
  assistant, Bluetooth pairing, banner, DISCOVER, trace-route, route on the
  map); the hardware tried (Unit C6L, M5Stack GPS V2 and its switches 2 and 7,
  BT-104D GNSS antenna); the three ways to the radio. Pictures made by
  `tests/capture_docs.c` and `scripts/docs_images.py`.

## 0.9.42 — 2026-12-18

### Major
- **Light animations**, on by default (Options › Screen and lock ›
  Animations), none of them redrawing the whole screen:
  - start-up: the screen fades in, the ring around the CORE5 diamond fills
    as the steps finish, and Home appears after a short fade to black that
    hides its first drawing;
  - closing (update, language, RESTART): a "CORE5 restarts…" screen, then
    a fade to black;
  - banners slide down from the top (180 ms, only their band redrawn).
- The fades are done by the backlight hardware (LEDC): no drawing, no CPU.

### Minor
- Serial log: "radio link: waiting for the radio (bluetooth mode)" at
  start instead of "no port (was the Grove port)", no more "was the no
  port"; a USB device in the Bluetooth or Grove mode is "not used for the
  radio" instead of "MeshCore companion expected"; "closing: fade to
  black" before a restart.
- The home radar stays still: measured at 636 × 407 px (258 kpx per image),
  a sweep at 6 images/s would keep the drawing busy about 45 % of the time.
- prefs.txt: `animations`.
- 1231 texts (FR, ES).

## 0.9.41 — 2026-12-18

### Major
- **New welcome assistant**: up to six screens and a summary. Language and
  clock (24 h / 12 h), the MeshCore radio, **Wi-Fi** (networks found,
  password), **time zone** (only without Wi-Fi), your node (name and radio
  settings together), PIN. Each screen has **SKIP**, plus **SKIP ALL**.
  **Ready** sums it up, one touchable line per screen to go back to it;
  CORE5 restarts only when the language changed.
- **Path on the map**: a long press on a channel message relayed by a
  repeater offers "Path on the map": the route in amber from your position
  through each placed repeater (numbered, named), view fitted, a cross to
  clear it. A contact reached through repeaters has **ON THE MAP** on its
  sheet (up to the contact when it advertises its position).
- **Bluetooth companion signal** in the RADIO panel ("signal -61 dBm"),
  with advice under -90 dBm.
- The **Bluetooth icon** of the top bar opens the RADIO sheet directly.

### Minor
- Serial log: the radio lines under one tag (`radio:`), read by
  core5_log.py with `c6l:`, `usb-radio:` and `ble-radio:`; no more failed
  `CMD_DEVICE_QUERY` write lines from the companion; a radio without battery
  said once ("no battery (0 mV)"), the voltage again only after a 50 mV
  change.
- Side menu: only the active tab stays lit; a tab touched before no
  longer keeps a violet halo (a hover left by the touch screen).
- When two repeaters share a one-byte identifier, the path prefers a
  repeater, then one with a position, then the most recently heard.
- 1228 texts (FR, ES).

## 0.9.40 — 2026-12-18

### Major
- **Bluetooth icon in the top bar**, right of the clock: lavender when the
  companion answers, amber while it connects, reconnects or after a loss. A
  touch opens Options › LoRa radio.
- **Banners "Bluetooth companion lost"** (4 s without an answer after being
  ready) **and "back"**. Changing the mode shows none.
- **The radio in one touch**: a "RADIO · BLUETOOTH" chip top right of the
  NETWORK card of the home page (lavender when the radio answers, amber
  otherwise). A touch opens a sheet with the four modes (AUTOMATIC, USB
  COMPANION, BLUETOOTH COMPANION, UNIT C6L (GROVE)), the radio's state and,
  in Bluetooth, the search and the PIN.
- **The radio's battery** in Options › LoRa radio: "Radio battery: 3.92 V
  (about 63 %)". Asked 2 s after the connection, then once a minute
  (CMD_GET_BATT_AND_STORAGE); an old firmware that refuses is asked again an
  hour later only.
- **Several Bluetooth companions**: up to four stay paired. The panel lists
  the ones paired before ("Other companions paired before"); one touch
  switches without pairing again. FORGET removes the one used (its keys) and
  brings back the most recent other.

### Minor
- Wi-Fi: the first retry of a remembered network after 0.3 s instead of
  1.5 s (refusal 2 or 202 right after the ESP32-C6 starts).
- Bluetooth log: "securing the link (keys of the last pairing, or the PIN)"
  instead of "pairing … (PIN)" when only the keys are used; "another
  companion chosen" when switching; "MeshCore: radio battery … mV".
- prefs.txt: lines `ble_other1` to `ble_other3`.
- 1181 texts (FR, ES).

## 0.9.39 — 2026-12-17

### Major
- **Bluetooth reconnects by itself at start.** The paired companion was
  only reached again after a search: the Bluetooth state stayed
  "unavailable" once the stack was ready, and reconnecting was only tried
  when "idle". It turns idle as soon as Bluetooth is ready: the Tab5
  reconnects by itself, with the pairing keys, without the PIN. Log:
  `reconnecting to the paired companion`.

## 0.9.38 — 2026-12-17

### Major
- **The Bluetooth companion really pairs (PIN).** Trial of 17/12 with the
  Unit C6L: 0.9.37 found it and connected, but the C6L refused every write
  ("write refused (261)", insufficient authentication). It accepts the
  notification subscription without encryption, and CORE5 only paired when
  that subscription was refused. Now pairing (the PIN, or the keys of the
  last time) always happens before the companion is called ready and kept;
  a write refused for want of pairing starts it and is sent again once the
  link is encrypted.
- **Bluetooth PIN: six dots** instead of four on the keypad, and OK asks
  for all six digits ("6 digits"). The Tab5 lock code keeps its 4 to 6
  digits.
- **CANCEL the pairing.** A CANCEL button under the PIN keypad and during
  the connection or the pairing: the keypad closes and the Bluetooth
  operation stops ("Pairing cancelled"). Leaving the page, or choosing
  another page or mode, cancels by itself.

## 0.9.37 — 2026-12-17

### Major
- **Bluetooth ready in a second instead of about 100.** The ESP-Hosted
  1.4.1 firmware of the Tab5's ESP32-C6 turns its Bluetooth on by itself
  and knows no "BT init" request: 0.9.36 asked anyway, waited 5 s per try
  and tried 20 times. It is now asked only of a C6 firmware 2.x or newer,
  once. In the 0.9.36 trials Bluetooth never finished starting, so no
  search could run.
- **The search starts as soon as BLUETOOTH is chosen**, in the Options and
  in the assistant, when no companion is paired. **SEARCH** stays touchable
  while Bluetooth starts: "Bluetooth starts on the Tab5… the search begins
  as soon as it is ready".
- **Other devices nearby**: named devices that do not advertise as a
  MeshCore companion are listed and touchable; connecting checks the
  service.
- Nothing found: the line says to check the Bluetooth firmware and that no
  phone is connected to the companion (it hides then).

### Minor
- No more "USB-A port" warning in the BLUETOOTH or GROVE mode: a Unit C6L
  powered by the USB-A port is no problem.
- Log: every device seen during a search (name, address, signal, service
  advertised or not), the summary (companions, other devices, unnamed
  devices), the Bluetooth start time, and a warning when the ESP32-C6 does
  not answer over Bluetooth after 10 s (shown in the panel too).
- 1168 texts (FR, ES).

## 0.9.36 — 2026-12-17

### Major
- **Bluetooth companions (on trial).** Every MeshCore companion running the
  Bluetooth firmware offers the same service (Nordic UART) and the same
  protocol: one pairing in CORE5 works for all.
  - Options › LoRa radio › Radio module: a new **BLUETOOTH** choice, with
    **SEARCH** (8 s), the companions found and their signal, the **PIN** on
    a keypad (123456 by default, or the one shown on the companion), then
    **FORGET**. The Tab5 reconnects by itself to the paired companion,
    without asking the PIN again.
  - **AUTOMATIC**: USB first, then the paired Bluetooth companion, then the
    Grove port.
  - **Welcome assistant**: the step "Your MeshCore radio" offers AUTOMATIC,
    USB COMPANION, **BLUETOOTH COMPANION** and UNIT C6L (GROVE), with the
    search and the PIN on the spot; the page scrolls when taller than the
    screen.
  - Technical: the Bluetooth is the Tab5's ESP32-C6 (HCI over ESP-Hosted),
    the NimBLE stack runs on the ESP32-P4 (central, one link, memory in
    PSRAM, pairing keys in NVS). It starts only when used. The ESP32-C6
    firmware is not touched.

### Minor
- The "Two radios" warning names Bluetooth when it is the one used; the
  Grove port radio is watched during Bluetooth too.
- The settings keep the paired companion (address, type, name), never its
  keys.
- Documentation (EN/FR): "Pair a Bluetooth companion".
- Texts: 1161 (French, Spanish).

## 0.9.35 — 2026-12-17

### Major
- **CORE5 without a Unit C6L.** Made first for those who have a MeshCore
  companion (RAK, Heltec, LilyGO, Seeed…) and no Unit C6L:
  - **boards with a USB-to-serial chip** on the USB-A port: **CP210x**
    (Heltec V2/V3, older T-Beams…), **CH340/CH341**, **CH9102/CH343** and
    **FTDI**. CORE5 sets the chip to 115 200 baud, 8N1, and leaves DTR and
    RTS idle so the ESP32 behind it does not restart. On trial: not yet
    checked on a real board;
  - **set-up assistant**: a new step **Your MeshCore radio** (AUTOMATIC, USB
    COMPANION, UNIT C6L (GROVE)), with what answers, live; five steps instead
    of four;
  - **without a radio**, Options › LoRa radio says what to plug in, USB
    first: "No MeshCore radio yet: plug a MeshCore companion with its USB
    firmware into the USB-A port (or a Unit C6L into the Grove port).";
  - the "board that does not answer as a companion" message names the
    MeshCore flasher (flasher.meshcore.io); "Meanwhile, the Grove port is
    used" is no longer said when no radio answers there.

### Minor
- Only the Prolific PL2303 chip is left "not supported".
- README, documentation (EN/FR): the USB companion comes first, the Unit C6L
  becomes the other choice.
- `core5_log.py`: the summary describes the **last** start of the file (it
  took the first) and counts them; the file is named after the last start's
  version; a **Radio** section gathers the Grove port and USB.
- Log: "radio link" instead of "C6L link", Grove port messages without
  "Unit C6L".
- Texts: 1131 (French, Spanish).

## 0.9.34 — 2026-12-14

### Major
- **Large text: the start-up freeze is gone.** The 14/12 log (0.9.32) showed
  the cause: while a drawing thread was drawing a text, that text got
  shorter; LVGL then stopped on the new end of the text without ever moving
  on (15 million look-ups of U+0000 in 20 s), and the safe start restarted
  the Tab5. Every text is now drawn from its own copy, taken when its
  drawing starts, which nothing else writes: the loop can no longer get
  stuck, whatever the text. The large text stays available.

### Minor
- The serial log reports any text changed while it was drawn
  (`text changed while it was being drawn`, with the before and after), to
  find and fix the text that changes at its source; the safe start adds it
  to its message when it restarts.
- Regression test: the freeze is reproduced (a text shortened while drawn,
  LVGL alone stays stuck) and the copy removes it.
- No change to LVGL: the copy goes through the linker (`--wrap`).

## 0.9.33 — 2026-12-14

### Major
- **INSTALL and the battery.** On battery, an update installs from 20 %
  only: under it, INSTALL is greyed and says why ("Battery at 12 %: plug the
  USB-C cable to install"). With the USB-C cable, always. Level not known yet:
  only with the cable. During the download, cable gone and battery under
  10 %: the download stops cleanly, nothing changes. The new version is still
  announced (pastille, banner). A cut during an installation never broke the
  Tab5 anyway (the running version stays until the new one is checked): this
  avoids a failed installation.

### Minor
- Contains the 0.9.32 diagnosis of the stuck start with the large text.
- Tests: the battery steps keep the simulated mesh on its timeline.
- Language packs: 1122 texts.

## 0.9.32 — 2026-12-14

### Minor
- Safe start, checked on the Tab5 (14/12): with the large text, the start
  stuck twice, restarted by itself each time, and the third start put the
  settings of the last good start back.
- Diagnosis of that stuck start: a drawing thread keeps looking up
  characters that the large small-text font does not have. When a start is
  stuck, the log now lists the last ones (`characters sent on to the emoji`),
  to find the text at fault.

## 0.9.31 — 2026-12-14

### Major
- **Hardware not compatible with CORE5: the Tab5 says so.** A device on the
  USB-A port that cannot work gets a banner (also in Ne pas déranger; a
  touch opens Options › LoRa radio) and a line under Connection, with its
  USB ID: no serial port (keyboard, memory stick, hub), a USB-to-serial chip
  (CP210x, CH34x, FTDI, PL2303) not supported yet, or a board that does not
  answer as a MeshCore companion (Bluetooth or repeater firmware…).
- **AUTOMATIC goes back to the Grove port** when the USB board cannot work,
  instead of staying without a radio.
- **Safe start.** A start that does not finish no longer needs the microSD
  pulled out (14/12: the large text stopped 0.9.29 at the start-up screen,
  at every start). A start that draws nothing for 20 s restarts by itself;
  after two starts in a row that did not finish, the settings of the last
  good start come back (the others are kept in core5/config/prefs.bad.txt)
  and a banner says so; after four, the Tab5 goes back to the previous
  program, once. A start is good 30 s after "ready", or when RESTART is
  touched in the Options.

### Minor
- README: "Unit C6L only" becomes "Unit C6L on the Grove port; USB
  companions on trial", with the boards that should work.
- Language packs: 1119 texts (French and Spanish, built in as well).

## 0.9.30 — 2026-12-14

### Major
- **Updates follow your choice.** Check for updates automatically off: no
  check by itself, no banner, no pastille (SEARCH still works). Offer beta
  versions too off: only official versions are announced, and a beta found
  earlier is no longer shown. Turning one of them on asks GitHub again
  within seconds instead of the next day.
- **Sooner:** the automatic check runs 3 s after Internet comes (10 s in
  0.9.29, a minute before).

### Minor
- Tests: a channel message of the simulated radio no longer counts as an
  unexpected update banner (the flake seen once under load).

## 0.9.29 — 2026-12-14

### Major
- **New version: a pastille on every page.** The automatic check now runs
  10 s after Internet comes (Wi-Fi connected), instead of a minute after
  the start, then once a day. A new version lights an update icon with a
  pink dot beside the clock and puts a pink dot on Options, on every page
  and in Ne pas déranger (silently), until it is installed; a touch on the
  icon opens Options › Update and about. The banner, held back by a
  message banner or Ne pas déranger, now comes as soon as it can (it used
  to be lost) and says INSTALL brings it over Wi-Fi.
- **Two radios: no more false warnings.** With nothing on the Grove port,
  the open line picks up noise, and the 0.9.28 check now and then took it
  for a radio. Only the exact answer to its question, within 2 s, counts
  now. A short USB cut no longer forgets a radio heard on the Grove port.

### Minor
- Log: `two radios: the USB one is gone, the Grove port is used again`
  instead of a misleading `no radio answers any more` when the USB radio
  goes away.
- Language packs: 1111 texts (French and Spanish, built in as well).

## 0.9.28 — 2026-12-14

### Major
- **Two radios plugged in: a warning.** With a radio on the USB-A port in
  use, the Tab5 asks the Grove port every 10 s whether a radio is still
  there (nothing goes on the air). If one answers: a banner, also in Ne pas
  déranger, and a line in Options › LoRa radio › Radio module, until it is
  unplugged. Nothing is damaged by two radios, but the one left on the Grove
  port keeps its own identity and its messages no longer show.

### Minor
- Home radar: with five nodes of unknown position (and other counts), one
  was rounded just outside the disc and the radar refused to draw (seen
  with the Heltec T096).
- `core5_log.py`: SEND OVER USB touched while a recording runs: the microSD
  files are saved too (they used to stay inside the recording only).
- Language packs: 5 new texts (French and Spanish, built in as well).

## 0.9.27 — 2026-12-14

### Major
- **French and Spanish built in**: the set-up assistant offers English,
  Français and Español at the very first start, with no microSD pack and no
  Wi-Fi. A pack on the microSD wins when it is as recent as the firmware's
  texts or newer (UPDATE still fetches one).
- **Fix: a restart from the Options no longer undoes an update.** RESTART in
  the first 30 s of a new version (a language pack, for example) counted as
  a failure, and the Tab5 went back to the previous version. The new
  version is now kept first.

### Minor
- microSD: a card that answers but does not start (seen after a software
  restart) gets a second try before the Tab5 falls back to its internal
  storage.
- Serial log: `language: fr pack (built in)` or `(microSD)`, and what asked
  a restart (`restart asked: RESTART, Keyboard and language`…).

## 0.9.26 — 2026-12-14

### Major
- **MeshCore radio over USB (to be tested)**: a MeshCore companion with the
  *USB* companion firmware, plugged into the Tab5's USB-A port, works like
  the Unit C6L on the Grove port. Options › LoRa radio › Radio module ›
  Connection: AUTOMATIC (USB when a companion is plugged in there, else the
  Grove port), GROVE or USB. First board to try: Heltec Mesh Node T096.
- **Large text**: Options › Screen and lock › Display › Text size, NORMAL or
  LARGE. The large letters are drawn sharp at their size (body 30 px, menus
  27 px, small lines 13 to 18 px), not enlarged; the left bar gets wider and
  the Options shortcuts use two lines. Applies after a restart (RESTART
  button).
- **Report a problem** in Options › Diagnostic: the QR code of the report
  page, its address and the way to go.
- **Fix: no more lost screen transfers.** The cause of the "transfer lost
  (PPA …)" lines: the PPA hardware bug DIG-734, which ESP-IDF 5.5.6 worked
  around for unturned areas only. CORE5 now carries ESP-IDF's later fix.

### Minor
- About 33 KB of internal RAM given back (large buffers and the stacks of the
  USB and GPS tasks now in the PSRAM).
- Texts say "radio module" instead of "Unit C6L" where both radios fit.
- Serial log: the radio link chosen (`radio link: …`), the text size, and
  for a lost screen transfer whether its area has the DIG-734 shape.
- Language packs: new texts in French and Spanish.

## 0.9.25 — 2026-12-14

A test version: the first update downloaded by 0.9.24, whose program runs
from the PSRAM.

### Minor
- Checks on the Tab5 whether the blue/cyan flashes during INSTALL are gone.
- Serial log at start: where the program runs (`program in the PSRAM: flash
  writes keep the cache on`).
- Confirmed on the Tab5 (14/12): no more flashes during an update.
- README and documentation: a **Report a problem** section, a button to the
  report page, and a link to it in the top bar of the documentation site.
- **CORE5 on M5Burner**: install in one click
  (https://burner.m5stack.com/KJ5AVE), first in the README and the
  documentation. M5Burner erases the whole memory: it is for the first
  install only; every update goes over Wi-Fi and keeps the settings.
- Documentation: every command comes for **Windows (PowerShell), macOS and
  Linux**, with a selector on the site (remembered) and three folding blocks
  on GitHub.
- `core5_log.py` finds the Tab5 by itself on Windows and macOS too (`-p`
  still works).

## 0.9.24 — 2026-12-13

### Major
- **No more blue/cyan flashes while writing to the flash memory** (the update
  above all): the program now runs from the PSRAM, so a flash write no longer
  cuts the screen off its image. To be confirmed on the Tab5 from the next
  update (0.9.24 → later): a download runs the code of the version already
  installed.
- **ERASE THE SENT LOGS** (Options › Diagnostics, after SEND OVER USB, with
  CONFIRM): removes from the microSD exactly the files sent; one written
  again since stays.

### Minor
- SEND OVER USB sends the QR reader's picture (`qr_vue.bmp`) intact (base64);
  it came out broken in 0.9.22 and 0.9.23.
- `core5_log.py --sd` does not save again a file already received
  (`~/core5-logs/received.txt`) and says which ones it skipped.
- The report page leaves pictures out of the report.
- Serial log: the restart after an update no longer says "(language)".
- 4 texts translated (French, Spanish).

## 0.9.23 — 2026-12-13

### Minor
- During an update (download, signature check, until the restart) the
  screen stays on: no screensaver, no sleep, no lock. After it, the delays
  count again from its end.
- The fixes of 0.9.22 for INSTALL (bar, no cyan flash) act from the
  download of this version on: a download runs the code of the version
  already installed.

## 0.9.22 — 2026-12-13

Fixes from the first update over Wi-Fi, and a simpler way to report a problem.

### Major
- **Problem report page**: [pierre747.github.io/Core5/report](https://pierre747.github.io/Core5/report/)
  records the Tab5's log over USB in Chrome, Edge or Opera, keeps only the
  version, the warnings, errors and crash report, masks names, addresses and
  keys, and lets you download the report or open a prefilled GitHub issue.
  Nothing leaves the browser by itself.
- **Logs of the microSD over USB**: Options › Diagnostics › SEND OVER USB,
  read by the report page or by `python3 core5_log.py --sd`, without removing
  the card.
- **Update progress bar** in Options › Update and about.

### Minor
- INSTALL: the screen no longer flashes cyan at each percent (downloads and
  screen redraws take turns; fewer redraws). To be confirmed on more Tab5s.
- The text of the download moves every 5 %, the bar every percent.
- 4 texts translated (French, Spanish).

## 0.9.21 — 2026-12-13

The first version that installs over Wi-Fi, from 0.9.20.

### Major
- **Emergency wipe**: Options › Screen and lock › HOLD TO ERASE EVERYTHING,
  then ERASE. Removes every contact and repeater of the Unit C6L, then the
  message history, the positions heard, the Wi-Fi passwords, the map keys,
  the backups, the logs and the map cache (microSD and Tab5 memory), then
  restarts. Settings, PIN code, language packs and permanent maps stay.
- **Set-up assistant** at the very first start: language, node name, radio
  preset of the region, optional PIN code; each step skippable. Settings
  from an earlier version count as set up: it does not show on an update.

### Minor
- Documentation and README: CORE5 works only with the M5Stack Unit C6L on
  the Grove port for now (no Bluetooth or USB MeshCore companions).
- Removing inactive contacts skips the nodes the radio does not keep
  instead of stopping.
- Documentation site: GitHub actions on Node.js 24 (checkout v5,
  upload-pages-artifact v5).
- 30 texts translated (French, Spanish).

## 0.9.20 — 2026-12-13

First public GitHub Release.

### Major
- **Update without a computer**: Options › Update and about › **INSTALL**
  (then CONFIRM) downloads the new version over Wi-Fi, checks its RSA-3072
  signature and restarts on it. A bar shows the progress; a version not
  signed with the CORE5 key, damaged or from elsewhere is refused and nothing
  changes.
- **Automatic return**: a new version starts “on trial”; if it does not
  reach the screens, the Tab5 goes back to the previous one at the next
  start. It is kept after 30 s without trouble.
- **Flash once over USB, with the complete image**: the Tab5's memory moves
  to two 6 MB places for the program. Settings, keys and history stay (the
  storage area does not move).

### Minor
- At start, the serial log says which place runs, whether the version is on
  trial and whether a version was refused; the installation is logged by
  quarters.
- The release package holds `ota_data_initial.bin` (in `flash_args`) and
  `signer.fish`, which signs the program before flashing and publishing. No
  eFuse is touched.
- Update: SEARCH is greyed out during an installation; the file's link must
  be exactly the one of the `Pierre747/Core5` Release (6 MB at most).
- Start-up screen: a long detail stays on one line, every step the same
  height.
- Documentation: a short README with an animated banner and tour, the full
  documentation in `DOCUMENTATION.md` and `DOCUMENTATION.fr.md`, and a site
  for it (light and dark themes, English and French), published by GitHub
  Pages from `main`.

## 0.9.19 — 2026-12-13

### Major
- **Start-up screen**: the CORE5 mark, the version and one line per step of
  the start (screen, storage, speaker, keys, Wi-Fi module, screens, message
  history, GPS, LoRa radio), green when done, amber when the Tab5 goes on
  without it. The screen lights up about 2 s earlier than before.
- **Options › Storage and backups › Content**: what CORE5 keeps on the
  microSD (or in the Tab5 memory), by kind, with the free space. EMPTY (map
  cache), ERASE (logs) and KEEP THE LATEST (backups), each behind CONFIRM.
  Measured in the background: the screen never freezes.
- **Fix: old messages no longer count as new at start-up.** Messages brought
  back from the history come back read: no badge, no banner, no chime.

### Minor
- Fix: EMPTY THE CACHE on the map now also empties the OpenStreetMap tiles
  and keeps the Geoapify daily quota count.
- Serial log: checks at start that display underruns can reach the log;
  notes each page opened and every frame longer than 250 ms (survey of a
  short cyan flash).
- Language packs: 43 new texts in French and Spanish.

## 0.9.18 — 2026-12-13

### Major
- The pink unread badge is on all three Messages cards: CHANNELS, DM and
  ROOMS.

### Minor
- Serial log: says when a channel's messages come back from the history.

## 0.9.17 — 2026-12-13

### Major
- The DM card counts conversations, like CHANNELS and ROOMS; unread direct
  messages show in a pink badge beside the count.

### Minor
- Serial log: what the history keeps just before a restart.
- A language pack is reported as outdated only when texts were added since.

## 0.9.16 — 2026-12-13

### Major
- **Message history kept** across restarts, updates and power cuts: one
  encrypted file per conversation (AES-256-GCM, readable only by this Tab5),
  on the microSD or in the Tab5 memory.
- **200 messages per conversation** (was 20); 50 shown, EARLIER MESSAGES
  loads 50 more.
- **UPDATE button for language packs** already on the card; a pack older
  than the firmware is reported.

### Minor
- Memory gauges redrawn only when a percentage changes.

## 0.9.15 — 2026-12-13

### Major
- **Memory gauges** in Options › Diagnostics: Tab5 (internal RAM, PSRAM,
  internal storage) and microSD.

### Minor
- Serial log: whether a trace-route came back, and why one was not sent.

## 0.9.14 — 2026-12-13

### Major
- **Trace-route** from a node's sheet: each hop by name with its SNR.
- **500 nodes** kept instead of 32, like the companion radio's contact list.
- **More reliable direct messages**: up to 3 sends, the last one by flood,
  then sent again when the contact is heard.
- **Search in Contacts** by name or start of key.

## 0.9.13 — 2026-12-13

### Minor
- Fix: removing the microSD while running froze Options › Storage. The card
  is now checked every second, released when it goes and taken back when it
  returns.
- Backups found with one reading of the folder.

## 0.9.12 — 2026-12-13

### Minor
- Fix: the screen's PPA rotation is paused while the QR scanner's camera
  streams (it could stall for the rest of the session).
- GitHub's answer logged in English whatever the interface language.

## 0.9.11 — 2026-12-12

### Major
- **Works without a microSD**: settings, PIN, API keys, Wi-Fi passwords,
  language packs and battery curve are kept in the Tab5's internal storage
  (3.9 MB). With a card, the card stays the reference.

## 0.9.10 — 2026-12-12

### Minor
- Page titles and cards of Messages, Contacts, Options and Map translated by
  the packs.
- Fix: no cyan screen when restarting.

## 0.9.9 — 2026-12-12

### Major
- **Interface in US English** by default (QWERTY keyboard, 12-hour clock).
- **French and Spanish language packs**, downloaded from Options to the
  microSD and applied at the next restart.

### Minor
- ñ ¿ ¡ in every font; serial log in English.
- Backups and logs renamed `core5-backup-NNN.txt` and `core5-log-NNN.txt`
  (older names still read).

## 0.9.8 — 2026-12-12

### Major
- **Scheduled Do not disturb** (22:00–07:00 by default).
- **Automatic time zone** from the position.
- **Battery curve** over 24 h with the estimated remaining time.
- **PIN code** at start-up and when unlocking (4 to 6 digits, stored hashed).

## 0.9.7 — 2026-12-12

### Minor
- Fix: missed touch clicks after a pause.
- Fix: a stuck PPA is retried less and less often instead of every 15 s.

## 0.9.6 — 2026-12-12

### Major
- **Touch click**: a short dry sound, distinct from the chimes (off by
  default).

## 0.9.5 — 2026-12-12

### Major
- **Pinch to zoom** on the map; momentum when a drag is released.

### Minor
- Two fingers no longer point at a position or open a sheet.

## 0.9.4 — 2026-12-12

### Major
- **A map without any key**: OpenStreetMap dark and light.
- **Approximate position without a key** (FreeIPAPI).

### Minor
- Serial log: why the approximate position is not asked.
- The PPA is retried after each lost transfer.

## 0.9.3 — 2026-12-12

### Minor
- Fix: 0.9.2 did not start (ESP-IDF per-task memory tracking removed).

## 0.9.2 — 2026-12-12

### Major
- **Smoother map**: drawn once per view, tile by tile; names hidden while
  dragging.
- **Approximate position** from the Internet address when there is no GPS.

### Minor
- Internal RAM given back (idle connections closed, thread stacks in PSRAM).
- The screen task runs above the background work.
- "GPS SEARCHING" instead of a misleading "0 SAT.".

## 0.9.1 — 2026-12-12

### Major
- Status bar icons: Do not disturb (crossed bell) and Offline (crossed
  cloud) beside the clock.

### Minor
- The 125 % enlarged interface of 0.9.0 is removed (too jagged).

## 0.9.0 — 2026-12-12

### Major
- **Notification sounds** through the Tab5's speaker (message, new contact,
  new version).
- **Automatic update check** against GitHub Releases.
- **Radar with real positions** on Home: the 12 nodes heard most recently at
  their true bearing and distance.

## Before 0.9.0

Beta builds 0.5 to 0.8.4 (December 2026) brought the firmware from a screen
test with simulated data to a full MeshCore client: Wi-Fi through the Tab5's
ESP32-C6, the Unit C6L companion link (contacts, channels, rooms, repeaters,
sensors), the map with MeshCore nodes, QR codes, the Options redesign in tiles
(0.7.0) and the MeshCore options (0.8.0). See
[docs/FIRMWARE_TAB5.md](docs/FIRMWARE_TAB5.md) (French) for every version.
