<p align="center">
  <picture>
    <source media="(prefers-color-scheme: light)" srcset="docs/readme/hero-en-light.svg">
    <img src="docs/readme/hero-en-dark.svg" alt="CORE5, MeshCore terminal for the M5Stack Tab5" width="900">
  </picture>
</p>

<p align="center">
  <a href="https://github.com/Pierre747/Core5/releases/latest"><img alt="Version" src="https://img.shields.io/badge/version-1.3.0%20stable-a855f7?style=for-the-badge"></a>
  <img alt="MeshCore" src="https://img.shields.io/badge/MeshCore-1.19-c49bff?style=for-the-badge">
  <img alt="Radio" src="https://img.shields.io/badge/radio-USB%20%C2%B7%20Bluetooth%20%C2%B7%20C6L-7e22ce?style=for-the-badge">
  <a href="LICENSE"><img alt="License MIT" src="https://img.shields.io/badge/license-MIT-e0457b?style=for-the-badge"></a>
</p>

<p align="center"><b>English</b> · <a href="README.fr.md">Français</a></p>

**CORE5 turns an M5Stack Tab5 into an off-grid messenger.** Pair it with
**any MeshCore companion**, and you talk to the whole mesh from a 5-inch touch
screen: no phone, no Internet, no app.

<p align="center">
  <img src="docs/images/en/tour.webp" alt="CORE5 starting, then Home, the radio, messages, contacts, the map and the Options" width="860">
</p>

> [!IMPORTANT]
> **CORE5 is open to every MeshCore companion.** It is no longer tied to the
> Unit C6L: a RAK, Heltec, LilyGO, Seeed… companion works as it is, plugged in
> by USB or paired over Bluetooth.

## 📡 Your radio, your way

| 🔌 **USB** | 📶 **Bluetooth** | 🧩 **Unit C6L** |
|:---|:---|:---|
| A companion with the **USB firmware**, on the Tab5's **USB-A** port (which powers it). | A companion with the **Bluetooth firmware**: SEARCH, then its **PIN**. The Tab5 reconnects to it by itself afterwards. | M5Stack's LoRa module, on the **Grove** port, in Grove mode. |
| Checked with the Heltec Mesh Node T096 and the Seeed Xiao ESP32-S3 + Wio-SX1262. | Up to four companions paired, one touch to switch between them. | [Its web flasher](https://pierre747.github.io/meshcore-m5stack-unit-c6l/) in one click. |

In **AUTOMATIC** (the default), CORE5 takes USB, then the paired Bluetooth
companion, then the Grove port. It only talks to your radio with the official
commands of the MeshCore companion protocol: it stays compatible with every
MeshCore device and app.

## ✨ What CORE5 does

<table>
  <tr>
    <td width="50%"><img src="docs/images/en/bluetooth.webp" alt="Pairing a Bluetooth companion with its PIN"><br><b>Bluetooth in one gesture</b>: Home's RADIO chip opens the radio window. Search, touch your companion, type its PIN.</td>
    <td width="50%"><img src="docs/images/en/route.webp" alt="A contact's route drawn on the map"><br><b>Paths on the map</b>: a contact's route, or the path of a relayed message, repeater by repeater.</td>
  </tr>
  <tr>
    <td><img src="docs/images/en/setup.webp" alt="The welcome assistant, screen by screen"><br><b>Welcome assistant</b>: language and clock, radio, Wi-Fi, your node, PIN code, then a summary.</td>
    <td><img src="docs/images/en/trace.webp" alt="A trace-route hop by hop"><br><b>Trace-route</b>: the route there and back to a node, with the signal at each hop.</td>
  </tr>
  <tr>
    <td><img src="docs/images/en/discover.webp" alt="DISCOVER: the nodes in range answer"><br><b>DISCOVER and ADVERTISE</b>: the nodes in direct range answer, and you announce yourself.</td>
    <td><img src="docs/images/en/banner.webp" alt="A new message banner sliding down from the top"><br><b>Banners</b>: new message, radio lost or back, new version; one touch takes you there.</td>
  </tr>
  <tr>
    <td><img src="docs/images/en/info.webp" alt="A message's info: repeaters it came through, signal"><br><b>Message info</b>: a long press shows which repeaters it came through, with the signal.</td>
    <td><img src="docs/images/en/quick-replies.webp" alt="Quick replies beside the field"><br><b>Quick replies</b>: 10 ready-made sentences, one touch from the message field.</td>
  </tr>
  <tr>
    <td><img src="docs/images/en/admin-console.webp" alt="A repeater's administration console"><br><b>Administer your repeaters</b>: remotely, with their password remembered and encrypted; neighbours, clock, power, restart, and a console for any command.</td>
    <td><img src="docs/images/en/pointing.webp" alt="Antenna pointing at a repeater"><br><b>Point your antenna</b>: the SNR both ways every 3 to 5 s, the best, and a beep that gets higher as the link improves.</td>
  </tr>
  <tr>
    <td><img src="docs/images/en/position-share.webp" alt="The 📍 key and a received position"><br><b>Share your position</b>: the 📍 key adds it to the message (GPS, fixed position or a point touched on the map).</td>
    <td><img src="docs/images/en/position-map.webp" alt="A received position on the map"><br><b>On the map</b>: a received position, from CORE5 or another MeshCore app, opens on the map with the distance.</td>
  </tr>
</table>

- 💬 **Talk**: channels (Public, #hashtag, private ones shared by QR code), direct messages with delivery receipts, rooms, quick replies.
- 🏷️ **Name**: rename a contact or a repeater your way, on your Tab5 only; its advertised name stays shown in small.
- 🗺️ **See**: the map (OpenStreetMap without a key, CARTO and Geoapify with [your free key](DOCUMENTATION.md#get-a-map-key-optional), your own tiles on the microSD), the nodes around you, the GPS.
- 🛠️ **Administer**: your repeaters remotely, with their password remembered and encrypted, and a console; point your antenna by ear.
- 🔐 **Keep**: encrypted history, PIN code, emergency wipe, no key or password ever in the logs.
- 🌍 **Live with it**: English, French, Spanish, German, Chinese; the letters of all Europe, with accents on a long press of the keyboard; 1,400 emoji and the flags; Wi-Fi; light animations; signed updates over Wi-Fi.
- 💾 **With or without a microSD**: without a card, everything is kept in the Tab5's memory, with a small offline map; only maps downloaded in advance need a microSD.

## ⚡ Get started in 3 steps

| | |
|:---:|---|
| **1** | **Get your radio ready.** A MeshCore companion: flash it with the [MeshCore flasher](https://flasher.meshcore.io) with the **USB** firmware (and plug it into the Tab5's USB-A port) or the **Bluetooth** one. Or a Unit C6L: its [web flasher](https://pierre747.github.io/meshcore-m5stack-unit-c6l/), **Grove** mode, the Tab5's Grove port. |
| **2** | **Install CORE5 in one click** with [M5Burner](https://burner.m5stack.com/JJ82DR) (Windows, macOS, Linux): plug the Tab5 in by USB-C, open CORE5, press **Burn**. The welcome assistant opens. |
| **3** | **Done!** Every update then comes **over Wi-Fi**, from the Tab5: Options › Update and about › **INSTALL**. Your settings stay. M5Burner is only for the first install: it erases the whole memory. |

<p align="center">
  <a href="https://burner.m5stack.com/JJ82DR"><img src="docs/readme/button-burner-en.svg" alt="Install CORE5 with M5Burner" width="440"></a>
  <a href="https://github.com/Pierre747/Core5/releases/latest"><img src="docs/readme/button-download-en.svg" alt="Download CORE5" width="440"></a>
</p>

> [!TIP]
> Rather use a terminal? The [documentation](DOCUMENTATION.md#install-and-update)
> gives the commands for Windows, macOS and Linux, with a copy of the factory
> firmware first. Nothing touches the Tab5's eFuses: you can always go back.

## 🧰 Hardware tried with CORE5

<table>
  <tr>
    <td align="center" width="33%"><img src="docs/images/hardware/unit-c6l.webp" alt="M5Stack Unit C6L" width="200"><br><b>M5Stack Unit C6L</b><br><sub>LoRa radio (SX1262 + ESP32-C6), 868 / 922 MHz, Grove port</sub></td>
    <td align="center" width="33%"><img src="docs/images/hardware/gps-v2.webp" alt="M5Stack GPS module V2" width="200"><br><b>M5Stack GPS V2</b><br><sub>ATGM336H-6N on the M5-Bus, switches <b>2 and 7</b> ON</sub></td>
    <td align="center" width="33%"><img src="docs/images/hardware/gnss-antenna.webp" alt="BT-104D spiral GNSS antenna" width="200"><br><b>BT-104D GNSS antenna (optional)</b><br><sub>Active spiral, GPS, GLONASS, BeiDou, Galileo (SMA), for on-the-go use, instead of the one-metre cable antenna supplied with the module; <b>cannot be used without a straight SMA male to SMA female adapter</b>, for the case to close</sub></td>
  </tr>
</table>

The details (wiring, switches, settings) are in the [documentation](DOCUMENTATION.md#hardware-tried-with-core5).

## 📚 Want every detail?

Each screen, the Options, your data, troubleshooting and building from source:
it is all in the documentation, in English and French, with a light and a dark
theme.

<p align="center">
  <a href="https://pierre747.github.io/Core5/documentation/"><img src="docs/readme/button-docs-en.svg" alt="Read the documentation" width="440"></a>
</p>

<p align="center"><sub>Also readable <a href="DOCUMENTATION.md">on GitHub</a> · What's new: <a href="CHANGELOG.md">changelog</a></sub></p>

## 🐞 Something wrong? Report it in 2 minutes

No need to know what a serial log is: the **report page** reads it in your
browser and keeps only what helps fix the problem.

| | |
|:---:|---|
| **1** | Plug the Tab5 into a computer with a USB-C cable and open the [report page](https://pierre747.github.io/Core5/report/) in **Chrome, Edge or Opera**. |
| **2** | Press **CONNECT**, do again on the Tab5 what goes wrong, then **STOP**. To add the Tab5 logs: Options › Diagnostic › **WRITE THE LOGS**, then **SEND OVER USB** while it records. |
| **3** | Read the report, then **DOWNLOAD IT** or **OPEN A GITHUB ISSUE** with it. |

<p align="center">
  <a href="https://pierre747.github.io/Core5/report/"><img src="docs/readme/button-report-en.svg" alt="Report a problem" width="440"></a>
</p>

> [!NOTE]
> **Private by design.** The report keeps the version, the warnings, the errors
> and a crash report if there is one, nothing else. Network and node names, IP
> and MAC addresses, keys and passwords are masked, and nothing leaves your
> browser until you send it yourself. [How it works](DOCUMENTATION.md#report-a-problem).

## 🙏 Thanks

<table>
  <tr>
    <td align="center" width="140">
      <a href="https://github.com/ArtGateOne"><img src="https://github.com/ArtGateOne.png?size=200" width="88" alt="ArtGateOne" style="border-radius:50%"><br><b>ArtGateOne</b></a>
    </td>
    <td>
      <b>First tester of CORE5.</b> Almost every version tried on his Tab5 (ST7123 screen, USB companion), dozens of detailed logs, and issues
      <a href="https://github.com/Pierre747/Core5/issues/2">#2</a> to <a href="https://github.com/Pierre747/Core5/issues/9">#9</a>:
      the USB-A port, GPS, fonts, the internal memory, replies, the time zone, night vision and the power supply. Many fixes of 1.0 and 1.1 come from his reports. Thank you!
    </td>
  </tr>
</table>

## ❤️ Credits

- 📡 [MeshCore](https://github.com/meshcore-dev/MeshCore), the open LoRa mesh CORE5 talks to.
- 🎨 [LVGL](https://lvgl.io) for the interface, [ESP-IDF](https://github.com/espressif/esp-idf) for the Tab5.
- 📄 CORE5: [MIT license](LICENSE); the fonts and other components keep theirs ([details](THIRD_PARTY_NOTICES.md)).

<sub>The interface pictures are drawn by CORE5's own code, with an invented mesh. Independent community project, not affiliated with MeshCore, M5Stack or Espressif.</sub>
