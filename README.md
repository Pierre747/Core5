<p align="center">
  <picture>
    <source media="(prefers-color-scheme: light)" srcset="docs/readme/hero-en-light.svg">
    <img src="docs/readme/hero-en-dark.svg" alt="CORE5, MeshCore terminal for the M5Stack Tab5" width="900">
  </picture>
</p>

<p align="center">
  <a href="https://github.com/Pierre747/Core5/releases"><img alt="Version" src="https://img.shields.io/badge/version-0.9.25%20beta-a855f7?style=for-the-badge"></a>
  <img alt="MeshCore" src="https://img.shields.io/badge/MeshCore-1.19-c49bff?style=for-the-badge">
  <a href="LICENSE"><img alt="License MIT" src="https://img.shields.io/badge/license-MIT-e0457b?style=for-the-badge"></a>
</p>

<p align="center"><b>English</b> · <a href="README.fr.md">Français</a></p>

**CORE5 turns an M5Stack Tab5 into an off-grid messenger.** Plug your
MeshCore radio into it (a RAK, Heltec, LilyGO or Seeed companion by USB, or an
M5Stack Unit C6L), and you can talk to the whole MeshCore mesh from a 5-inch
touch screen: no phone, no Internet, no app.

- 💬 **Talk**: channels, direct messages with delivery ticks, rooms.
- 🗺️ **See**: the nodes around you on a map and a radar, a trace-route hop by hop.
- 🔋 **Live with it**: history kept, Wi-Fi, GPS, PIN code, in English, French or Spanish.

> [!IMPORTANT]
> **Your radio: a MeshCore companion on the USB-A port, or a Unit C6L on the
> Grove port.** Any MeshCore companion running the **USB companion firmware**
> goes on the Tab5's USB-A port (**always USB-A**, never USB-C): boards with native USB (nRF52840, ESP32-S3…;
> checked with the Heltec Mesh Node T096) and, since 0.9.35, boards with a
> USB-to-serial chip (CP210x, CH340/CH9102, FTDI; on trial). No Unit C6L is
> needed. Since 0.9.36, **Bluetooth** companions too (on trial): SEARCH, then
> the PIN. The Tab5 says it when what is plugged in cannot work.

<p align="center">
  <img src="docs/readme/tour-en.gif" alt="CORE5 starting, then Home, Messages, Contacts and Options" width="800">
</p>

## ⚡ Get started in 3 steps

| | |
|:---:|---|
| **1** | **Prepare your radio.** A MeshCore companion: flash it with the **USB companion** firmware ([MeshCore flasher](https://flasher.meshcore.io)), plug it into the Tab5's USB-A port. Or a Unit C6L: its [web flasher](https://pierre747.github.io/meshcore-m5stack-unit-c6l/), **Grove** mode, the Tab5's Grove port. |
| **2** | **Install CORE5 in one click** with [M5Burner](https://burner.m5stack.com/KJ5AVE) (Windows, macOS, Linux): plug the Tab5 in by USB, open CORE5, touch **Burn**. |
| **3** | **That's it!** Every update then comes **over Wi-Fi**, from the Tab5 itself: Options › Update › **INSTALL**. Your settings stay. M5Burner is for the first install only: it erases the whole memory. |

<p align="center">
  <a href="https://burner.m5stack.com/KJ5AVE"><img src="docs/readme/button-burner-en.svg" alt="Install CORE5 with M5Burner" width="440"></a>
  <a href="https://github.com/Pierre747/Core5/releases"><img src="docs/readme/button-download-en.svg" alt="Download CORE5" width="440"></a>
</p>

> [!TIP]
> Prefer a terminal? The [documentation](DOCUMENTATION.md#install-and-update)
> gives the commands for Windows, macOS and Linux, with a copy of the factory
> firmware first. Nothing touches the Tab5's eFuses: you can always go back.

## 📚 Want all the details?

Every screen, the Options, your data, troubleshooting and building from
source: it is all in the documentation, in English and French, with a light
and a dark theme.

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
| **2** | Touch **CONNECT**, do again what goes wrong on the Tab5, then **STOP**. To add the logs of the microSD: Options › Diagnostics › **WRITE THE LOGS**, then **SEND OVER USB** while it records. |
| **3** | Read the report, then **DOWNLOAD** it or **OPEN A GITHUB ISSUE** with it. |

<p align="center">
  <a href="https://pierre747.github.io/Core5/report/"><img src="docs/readme/button-report-en.svg" alt="Report a problem" width="440"></a>
</p>

> [!NOTE]
> **Private by design.** The report keeps the version, the warnings, the
> errors and a crash report, nothing else. Network and node names, IP and MAC
> addresses, keys and passwords are masked, and nothing leaves your browser
> until you send it yourself. [How it works](DOCUMENTATION.md#report-a-problem).

## ❤️ Credits

- 📡 [MeshCore](https://github.com/meshcore-dev/MeshCore), the open LoRa mesh CORE5 speaks to.
- 🎨 [LVGL](https://lvgl.io) for the interface, [ESP-IDF](https://github.com/espressif/esp-idf) for the Tab5.
- 📄 CORE5: [MIT licence](LICENSE); fonts and other components keep their own ([details](THIRD_PARTY_NOTICES.md)).

<sub>Independent community project, not affiliated with MeshCore, M5Stack or Espressif.</sub>
