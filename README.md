# ◈ CORE5

**MeshCore · M5Stack Tab5**

*An off-grid communications terminal. Designed for clarity.*

![Version](https://img.shields.io/badge/CORE5-0.7.1-A855F7?style=flat-square&labelColor=111118)
![Status](https://img.shields.io/badge/status-development_beta-55515F?style=flat-square&labelColor=111118)
![Platform](https://img.shields.io/badge/platform-ESP32--P4-55515F?style=flat-square&labelColor=111118)
![UI](https://img.shields.io/badge/UI-LVGL-55515F?style=flat-square&labelColor=111118)
[![License](https://img.shields.io/badge/license-MIT-55515F?style=flat-square&labelColor=111118)](LICENSE)

[English](#english) · [Français](#français) · [Development branch](https://github.com/Pierre747/Core5/tree/dev/core5)

<img src="docs/screenshots/01_accueil.webp" alt="CORE5 home dashboard in demonstration mode" width="100%" />

<sub>01 / HOME — Desktop demonstration · Démonstration sur ordinateur</sub>

</div>

---

## English

CORE5 is an independent, native **MeshCore companion terminal for the M5Stack Tab5**. It combines LoRa messaging, network awareness, GPS positioning and online/offline mapping in a minimalist, touch-first interface — without requiring a phone for everyday operation.

The Tab5 runs the interface; the external Unit C6L handles MeshCore radio communications. The same application core and UI run in a Linux desktop simulator and in native ESP32-P4 firmware.

> [!IMPORTANT]
> **Development beta — v0.7.1.** This README describes [`dev/core5`](https://github.com/Pierre747/Core5/tree/dev/core5), not the older prototype on `main`. The firmware integrates real hardware and radio data; the desktop simulator uses demonstration mesh data. Full end-to-end hardware validation is ongoing. This is not a production-ready release.

### 01 / Features

| Module | Capabilities |
| :--- | :--- |
| **Home** | Radio frequency, SF, CR and bandwidth; node activity, last signal, unread messages and last advert; animated SITREP visualization in supported UI modes; connection indicator and quick advert. |
| **Messages** | Direct messages, public/hashtag/private channels and room servers; local unread tracking, acknowledgments, retransmission, observed channel relays and stored relay paths; confirmed local deletion and history clearing. |
| **Channels & rooms** | Create or join channels, generate private keys, share compatible QR codes, guest/password room login, byte-limit enforcement and radio-confirmed removal. |
| **Contacts** | Client/repeater/room/sensor identification; zero-hop discovery, direct or flood adverts, auto-add rules, hop limits and inactive-contact cleanup; contact QR sharing/import. |
| **Node details** | Advertised coordinates, last-heard age, distance and available signal/battery information; repeater status and sensor telemetry requests with login and error handling. |
| **Map** | Online and offline basemaps, touch panning/zooming, reticle, recentering, copyable coordinates, GPS or fixed position, and type-specific markers for nodes with advertised locations. |
| **Options** | Five quick toggles and twelve settings categories; profile, LoRa presets and TX power, contacts, notifications/DND, GPS/maps, Wi-Fi, date/time, display/lock, keyboard/language, storage, diagnostics and version information. |
| **Input** | AZERTY, QWERTY and QWERTZ on-screen layouts, caps lock, printable ASCII, Noto emoji, text selection and clipboard; desktop mouse/keyboard support; masked sensitive fields. |
| **Device** | Battery and charging monitoring, backlight control, sleep/lock, purple/night-vision themes, automatic GPS/network time, microSD preferences, settings backups/restoration and diagnostic logs. |

**Radio link:** MeshCore companion protocol v3+, wired Grove UART at 115,200 baud, automatic wiring detection, startup synchronization of contacts/channels/pending messages, keep-alive and reconnection. No simulated nodes are injected into the Tab5 firmware.

**QR scanner:** native front-camera integration (SC202CS), quirc decoding, contact/channel import and MeshCore-compatible sharing. Camera operation is limited to the scanner view; real-world scanning reliability remains under validation.

### 02 / Hardware

| Component | Purpose | Official documentation |
| :--- | :--- | :--- |
| **M5Stack Tab5** | ESP32-P4 host, 5-inch 1280 × 720 display, touch, built-in camera and Wi-Fi, microSD. | [Tab5 ↗](https://docs.m5stack.com/en/core/Tab5) |
| **M5Stack Unit C6L** | ESP32-C6 + SX1262 LoRa radio; MeshCore companion firmware over Grove UART. Required for mesh communications. | [Unit C6L ↗](https://docs.m5stack.com/en/unit/Unit_C6L) |
| **M5Stack Module GPS v2.1** (`M003-V21`) | AT6668 GNSS receiver on the rear M5-Bus; optional live positioning, satellite/HDOP data and UTC time. | [Module GPS v2.1 ↗](https://docs.m5stack.com/en/module/Module_GPS_v2.1) |
| **microSD card** | Optional FAT32 storage for offline maps, tile cache, preferences, backups and logs. | [Tab5 ↗](https://docs.m5stack.com/en/core/Tab5) |

The C6L must run a **serial-compatible MeshCore companion firmware**, not its original factory application.

**Radio firmware:** [MeshCore for M5Stack Unit C6L](https://github.com/Pierre747/meshcore-m5stack-unit-c6l)

For the GPS v2.1, mount the module with the Tab5 powered off. Set switches **2 and 7 ON**, all others OFF, as specified for this project's Tab5 wiring (G7 RX / G6 TX, 115,200 baud, NMEA). See the [firmware guide](https://github.com/Pierre747/Core5/blob/dev/core5/docs/FIRMWARE_TAB5.md).

### 03 / Mapping & connectivity

- **Online:** CARTO Dark Matter and Geoapify, personal API keys, HTTPS, Wi-Fi scanning/reconnection and Internet availability checks.
- **Offline:** multiple microSD basemaps, PNG/JPEG/BIN tile formats, `layer.json` metadata, lower-zoom fallback and strict offline mode.
- **Cache:** background tile loading, RAM cache for operation without microSD, separate disk cache, resumable area downloads and quota management.
- **Position:** GPS/fixed/map-selected position, GPS drift filtering, zoom levels 2–19, node overlays based on advertised coordinates — never invented RF locations.

Wi-Fi is supplied by the Tab5's **internal** ESP32-C6; the **external** Unit C6L is used for LoRa. Map-provider keys, quotas, connectivity and terms apply. See [mapping documentation](https://github.com/Pierre747/Core5/blob/dev/core5/docs/MAPS.md).

### 04 / Build & run

#### Desktop simulator · Linux

Requirements: Git, C/C++ toolchain, CMake, SDL2 development libraries; OpenSSL, zlib, JPEG support and Python 3 for the relevant optional features/tests. Generated fonts and emoji assets are included.

```bash
git clone --branch dev/core5 --recurse-submodules https://github.com/Pierre747/Core5.git
cd Core5
cmake -S . -B build
cmake --build build -j 4
ctest --test-dir build --output-on-failure
./bin/main
```

```bash
# Smaller desktop window
MESHCORE_SIMULATOR_ZOOM=0.75 ./bin/main

# Compact layout
MESHCORE_SIMULATOR_SIZE=320x480 ./bin/main
```

Logical landscape resolution: **1280 × 720**; window scales: 1.0, 0.75 and 0.5. VS Code: open `simulator.code-workspace`, select the GDB debug configuration, press **F5**. Linux is the documented target; Windows/macOS have not been validated.

#### Native firmware · Tab5

Install and activate **ESP-IDF v5.5.6** with the ESP32-P4 toolchain. Back up the original firmware before flashing; use the actual serial port of your device.

```bash
cd firmware
idf.py set-target esp32p4
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

Read the [Tab5 firmware guide](https://github.com/Pierre747/Core5/blob/dev/core5/docs/FIRMWARE_TAB5.md) before flashing, including hardware revisions, backup/restore and component dependencies.

### 05 / Architecture & security

| Path | Role |
| :--- | :--- |
| `src/app/` | Shared model, companion protocol, geolocation, network, storage and tile pipeline. |
| `src/ui/` | LVGL workspaces, screens, widgets, typography and input. |
| `src/platform/` | Platform-specific networking and key backends. |
| `firmware/` | ESP-IDF target, display/touch, Grove radio, GPS, Wi-Fi, power and camera drivers. |
| `tests/` · `tools/` | CTest regression suites, map packer/probe, asset generation and diagnostics. |

The original interface combines a restrained black-and-purple palette, custom typography (Oxanium, Rajdhani, D-DIN and Liberation) and Noto emoji. Shared C code, bounded data structures, PSRAM allocations and partial rendering support the embedded target.

**Data protection:** API keys and saved Wi-Fi credentials can be stored in AES-256-GCM sealed files on microSD, using a device-derived key. This protects against reading the card alone in ordinary use, not against an attacker with access to the device and card; the derivation is not a hardware-backed secret. Sensitive fields are masked, and copying/cutting from them is blocked. Settings backups exclude secrets.

**Current limits:** 32 nodes, 10 conversations and 20 messages per conversation in the shared model; older messages are dropped. Persistent full chat history is not promised. Bluetooth HID, audio and Internet-based firmware updates are not active on the Tab5; planned security hardening and signed updates are not delivered capabilities. The SITREP is a network visualization, not a directional RF radar.

### 06 / Documentation

[Tab5 firmware](https://github.com/Pierre747/Core5/blob/dev/core5/docs/FIRMWARE_TAB5.md) · [Hardware verification](https://github.com/Pierre747/Core5/blob/dev/core5/docs/VERIFICATION_TAB5.md) · [Hardware constraints](https://github.com/Pierre747/Core5/blob/dev/core5/docs/CONTRAINTES_TAB5.md) · [Mapping](https://github.com/Pierre747/Core5/blob/dev/core5/docs/MAPS.md) · [Data model](https://github.com/Pierre747/Core5/blob/dev/core5/docs/DATA_MODEL.md) · [UI architecture](https://github.com/Pierre747/Core5/blob/dev/core5/docs/UI_ARCHITECTURE.md) · [Font resources](https://github.com/Pierre747/Core5/blob/dev/core5/assets/fonts/README.md)

---

## Français

CORE5 est un **terminal compagnon MeshCore natif et indépendant pour le M5Stack Tab5**. Il réunit messagerie LoRa, suivi du réseau, positionnement GPS et cartographie en ligne/hors ligne dans une interface tactile et minimaliste, sans nécessiter de téléphone pour l'utilisation courante.

La Tab5 exécute l'interface ; le Unit C6L externe assure les communications radio MeshCore. Le même cœur applicatif et la même interface fonctionnent dans un simulateur Linux et dans le firmware natif ESP32-P4.

> [!IMPORTANT]
> **Bêta de développement — v0.7.1.** Ce README décrit [`dev/core5`](https://github.com/Pierre747/Core5/tree/dev/core5), et non l'ancien prototype sur `main`. Le firmware intègre les données réelles du matériel et de la radio ; le simulateur PC utilise des données mesh de démonstration. La validation matérielle complète reste en cours. Il ne s'agit pas d'une version de production.

### 01 / Fonctionnalités

| Module | Fonctionnalités |
| :--- | :--- |
| **Accueil** | Fréquence, SF, CR et bande passante ; activité des nœuds, dernier signal, messages non lus et dernière annonce ; visualisation SITREP animée dans les modes d'interface compatibles ; état de connexion et annonce rapide. |
| **Messages** | Messages directs, canaux publics/hashtags/privés et salons ; non-lus locaux, accusés, renvoi, suivi des relais entendus et conservation de leurs chemins ; suppression locale et effacement d'historique avec confirmation. |
| **Canaux et salons** | Création et adhésion, génération de clés privées, partage QR compatible, connexion aux salons en invité ou par mot de passe, limites en octets et suppression confirmée par la radio. |
| **Contacts** | Identification clients/répéteurs/rooms/capteurs ; découverte à zéro saut, annonces directes ou flood, règles d'ajout automatique, limite de sauts et nettoyage des inactifs ; partage/import de contacts par QR. |
| **Fiches des nœuds** | Coordonnées annoncées, dernière réception, distance et informations disponibles de signal/batterie ; demandes de statut des répéteurs et télémétrie des capteurs, avec gestion de connexion et des erreurs. |
| **Carte** | Fonds en ligne/hors ligne, déplacement et zoom tactiles, viseur, recentrage, coordonnées copiables, position GPS ou fixe et symboles distincts pour les nœuds géolocalisés. |
| **Options** | Cinq raccourcis et douze catégories : profil, préréglages LoRa et puissance TX, contacts, notifications/DND, GPS/carte, Wi-Fi, date/heure, écran/verrouillage, clavier/langue, stockage, diagnostic et version. |
| **Saisie** | Claviers virtuels AZERTY, QWERTY et QWERTZ, verrouillage des majuscules, ASCII imprimable, emojis Noto, sélection et presse-papiers ; clavier/souris sur PC ; champs sensibles masqués. |
| **Appareil** | Suivi de la batterie et de la charge, rétroéclairage, veille/verrouillage, thèmes violet/vision nocturne, heure automatique GPS/réseau, préférences microSD, sauvegarde/restauration des réglages et journaux. |

**Liaison radio :** protocole compagnon MeshCore v3+, UART filaire Grove à 115 200 bauds, détection automatique du câblage, synchronisation initiale des contacts/canaux/messages en attente, surveillance et reconnexion. Aucun nœud simulé n'est injecté dans le firmware Tab5.

**Scanner QR :** caméra frontale native (SC202CS), décodage quirc, import de contacts/canaux et partage compatible MeshCore. La caméra ne fonctionne que lorsque le scanner est ouvert ; la fiabilité en conditions réelles reste à valider.

### 02 / Matériel

| Composant | Rôle | Documentation officielle |
| :--- | :--- | :--- |
| **M5Stack Tab5** | Hôte ESP32-P4, écran 5 pouces 1280 × 720, tactile, caméra et Wi-Fi intégrés, microSD. | [Tab5 ↗](https://docs.m5stack.com/en/core/Tab5) |
| **M5Stack Unit C6L** | Radio LoRa ESP32-C6 + SX1262 ; firmware compagnon MeshCore sur UART Grove. Nécessaire aux communications mesh. | [Unit C6L ↗](https://docs.m5stack.com/en/unit/Unit_C6L) |
| **M5Stack Module GPS v2.1** (`M003-V21`) | Récepteur GNSS AT6668 sur le M5-Bus arrière ; position réelle, satellites/HDOP et heure UTC (facultatif). | [Module GPS v2.1 ↗](https://docs.m5stack.com/en/module/Module_GPS_v2.1) |
| **Carte microSD** | Stockage FAT32 facultatif pour cartes hors ligne, cache, préférences, sauvegardes et journaux. | [Tab5 ↗](https://docs.m5stack.com/en/core/Tab5) |

Le C6L doit disposer d'un **firmware compagnon MeshCore compatible série**, et non de son application d'usine.

**Firmware radio :** [MeshCore pour M5Stack Unit C6L](https://github.com/Pierre747/meshcore-m5stack-unit-c6l)

Pour le GPS v2.1, monter le module Tab5 éteinte. Placer les interrupteurs **2 et 7 sur ON**, les autres sur OFF, selon le câblage Tab5 de ce projet (G7 RX / G6 TX, 115 200 bauds, NMEA). Voir le [guide du firmware](https://github.com/Pierre747/Core5/blob/dev/core5/docs/FIRMWARE_TAB5.md).

### 03 / Cartographie et connectivité

- **En ligne :** CARTO Dark Matter et Geoapify, clés API personnelles, HTTPS, recherche/reconnexion Wi-Fi et vérification de l'accès Internet.
- **Hors ligne :** plusieurs fonds microSD, tuiles PNG/JPEG/BIN, métadonnées `layer.json`, repli sur un zoom inférieur et mode hors ligne strict.
- **Cache :** chargement en arrière-plan, cache RAM sans microSD, cache disque séparé, téléchargement de zones reprenable et gestion des quotas.
- **Position :** GPS/position fixe/point sur la carte, filtrage de la dérive GPS, zooms 2 à 19 et affichage des nœuds selon leurs coordonnées annoncées — jamais de localisation RF inventée.

Le Wi-Fi est assuré par l'ESP32-C6 **interne** de la Tab5 ; le Unit C6L **externe** est dédié à la LoRa. Les clés, quotas et conditions des fournisseurs de cartes s'appliquent. Voir la [documentation cartographique](https://github.com/Pierre747/Core5/blob/dev/core5/docs/MAPS.md).

### 04 / Compilation et lancement

#### Simulateur PC · Linux

Prérequis : Git, compilateurs C/C++, CMake, bibliothèques de développement SDL2 ; OpenSSL, zlib, support JPEG et Python 3 pour les fonctions/tests optionnels concernés. Les polices et emojis générés sont fournis.

```bash
git clone --branch dev/core5 --recurse-submodules https://github.com/Pierre747/Core5.git
cd Core5
cmake -S . -B build
cmake --build build -j 4
ctest --test-dir build --output-on-failure
./bin/main
```

```bash
# Fenêtre réduite
MESHCORE_SIMULATOR_ZOOM=0.75 ./bin/main

# Interface compacte
MESHCORE_SIMULATOR_SIZE=320x480 ./bin/main
```

Résolution logique paysage : **1280 × 720** ; facteurs de zoom 1, 0,75 et 0,5. VS Code : ouvrir `simulator.code-workspace`, choisir la configuration GDB, puis **F5**. Linux est la cible documentée ; Windows/macOS n'ont pas été validés.

#### Firmware natif · Tab5

Installer et activer **ESP-IDF v5.5.6** avec la chaîne ESP32-P4. Sauvegarder le firmware d'origine avant de flasher et adapter le port série à l'appareil.

```bash
cd firmware
idf.py set-target esp32p4
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

Consulter le [guide du firmware Tab5](https://github.com/Pierre747/Core5/blob/dev/core5/docs/FIRMWARE_TAB5.md) avant le flash : révisions matérielles, sauvegarde/restauration et dépendances des composants.

### 05 / Architecture et sécurité

| Répertoire | Rôle |
| :--- | :--- |
| `src/app/` | Modèle partagé, protocole compagnon, géolocalisation, réseau, stockage et traitement des tuiles. |
| `src/ui/` | Espaces LVGL, écrans, composants, typographie et saisie. |
| `src/platform/` | Réseau et gestion des clés propres aux plateformes. |
| `firmware/` | Cible ESP-IDF, écran/tactile, radio Grove, GPS, Wi-Fi, alimentation et caméra. |
| `tests/` · `tools/` | Tests CTest, outils cartographiques, génération des ressources et diagnostics. |

L'interface associe une palette noire et violette, une typographie personnalisée (Oxanium, Rajdhani, D-DIN et Liberation) et les emojis Noto. Le code C partagé, les structures bornées, les allocations PSRAM et le rendu partiel sont adaptés à la cible embarquée.

**Protection des données :** clés API et identifiants Wi-Fi mémorisés peuvent être scellés en AES-256-GCM sur microSD avec une clé dérivée de l'appareil. Cela protège contre la lecture isolée de la carte en usage ordinaire, pas contre un attaquant disposant de la tablette et de la carte ; la dérivation ne repose pas sur un secret matériel protégé. Les champs sensibles sont masqués et leur copie/coupe est bloquée. Les sauvegardes de réglages excluent les secrets.

**Limites actuelles :** 32 nœuds, 10 conversations et 20 messages par conversation dans le modèle partagé ; les plus anciens sont évincés. L'historique intégral persistant n'est pas garanti. Bluetooth HID, son et mises à jour par Internet ne sont pas actifs sur la Tab5 ; le durcissement de la sécurité et les mises à jour signées restent à venir. Le SITREP est une visualisation du réseau, pas un radar RF directionnel.

### 06 / Documentation

[Firmware Tab5](https://github.com/Pierre747/Core5/blob/dev/core5/docs/FIRMWARE_TAB5.md) · [Vérifications matérielles](https://github.com/Pierre747/Core5/blob/dev/core5/docs/VERIFICATION_TAB5.md) · [Contraintes Tab5](https://github.com/Pierre747/Core5/blob/dev/core5/docs/CONTRAINTES_TAB5.md) · [Cartographie](https://github.com/Pierre747/Core5/blob/dev/core5/docs/MAPS.md) · [Modèle de données](https://github.com/Pierre747/Core5/blob/dev/core5/docs/DATA_MODEL.md) · [Architecture UI](https://github.com/Pierre747/Core5/blob/dev/core5/docs/UI_ARCHITECTURE.md) · [Ressources typographiques](https://github.com/Pierre747/Core5/blob/dev/core5/assets/fonts/README.md)

---

<div align="center">

**Contribute / Contribuer**

[Issues](https://github.com/Pierre747/Core5/issues) · [Pull requests](https://github.com/Pierre747/Core5/pulls) · [Contribution notes](AGENTS.md)

**MIT** — Copyright © 2026 MeshCore T5 contributors.

<sub>Original project code: <a href="LICENSE">MIT</a> · Upstream simulator: <a href="licence.txt">MIT</a> · Fonts: SIL OFL 1.1 · Noto Emoji: Apache-2.0 · Other dependencies: <a href="THIRD_PARTY_NOTICES.md">third-party notices</a>.</sub>

<sub>Independent community project · Projet communautaire indépendant. Not an official M5Stack or MeshCore product.</sub>

**◈ CORE5**

</div>
