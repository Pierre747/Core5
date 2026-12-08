# Firmware Tab5 — bêta écran

Le dossier `firmware/` construit CORE5 pour le **M5Stack Tab5** (ESP32-P4) avec
ESP-IDF. Les écrans et l’application sont exactement ceux du simulateur
(`src/ui`, `src/app`) ; seul ce qui touche la carte est propre au firmware
(`firmware/main/tab5_*.c`).

## Ce qui est réel, ce qui est simulé

| Réel sur la Tab5 | Encore simulé ou absent |
| --- | --- |
| Écran 5" 1280 × 720 (tourné de 90°, comme le firmware de M5Stack) | Le réseau maillé : contacts, messages, radio (le module Unit C6L vient à l’étape suivante) |
| Tactile (GT911 ou ST7123, détecté au démarrage) | Le Wi-Fi (il passe par l’ESP32-C6 de la Tab5) : Options › Wi-Fi est indisponible |
| Rétroéclairage (Options › Affichage) | Le son, la batterie, l’horloge RTC, la caméra |
| Carte microSD : réglages, sauvegardes, journaux, tuiles de carte déjà présentes | Les clés API restent en mémoire vive (pas encore de NVS chiffrée) |
| Module GPS sur le M5-Bus : position sur la carte, heure UTC | |

Les trois écrans livrés avec la Tab5 sont reconnus : ILI9881C + GT911 (premières
Tab5), ST7123 et ST7121 (Tab5 plus récentes).

## 1. Installer ESP-IDF 5.5 (une fois)

Sur CachyOS / Arch :

```fish
sudo pacman -S --needed git wget flex bison gperf python cmake ninja ccache dfu-util libusb
mkdir -p ~/esp; cd ~/esp
git clone -b v5.5.6 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf; ./install.sh esp32p4
```

Puis, dans chaque nouveau terminal où tu compiles (Fish) :

```fish
. ~/esp/esp-idf/export.fish
```

Le port série de la Tab5 apparaît en `/dev/ttyACM0`. S’il est refusé :
`sudo usermod -aG uucp $USER`, puis ferme et rouvre ta session.

## 2. Sauvegarder le firmware d’origine (recommandé)

Avant le premier flash, garde une copie complète de la mémoire (16 Mo, quelques
minutes) :

```fish
python -m esptool --chip esp32p4 -p /dev/ttyACM0 read-flash 0 0x1000000 ~/tab5-origine.bin
```

Pour revenir au firmware d’origine plus tard :
`python -m esptool --chip esp32p4 -p /dev/ttyACM0 write-flash 0 ~/tab5-origine.bin`
(M5Burner propose aussi le firmware d’usine). Aucune étape ne touche aux eFuses :
tout est réversible.

La même commande affiche la **révision de la puce** (`Chip is ESP32-P4 (revision
v1.x)`). Le firmware est construit pour les révisions 1.x, comme les exemples
Tab5 d’Espressif. Si elle indiquait v3.x, mets
`CONFIG_ESP32P4_SELECTS_REV_LESS_V3=n` dans `firmware/sdkconfig.defaults`,
supprime `firmware/sdkconfig` et recompile.

## 3. Compiler et flasher

```fish
cd ~/MeshCore-T5/firmware
idf.py set-target esp32p4     # la première fois seulement
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

Le premier `build` télécharge les pilotes d’écran et de tactile
(`main/idf_component.yml`). `Ctrl+]` quitte le moniteur. Si le flash ne démarre
pas : maintiens BOOT, appuie sur RESET, relâche BOOT, puis relance la commande.

Au démarrage, le moniteur affiche notamment :

```
I (…) core5: CORE5 0.3.0, bêta écran (données simulées)
I (…) tab5: M5-Bus 5 V on
I (…) tab5: screen: ST7123
I (…) tab5: panel 720x1280 ready
I (…) tab5-lvgl: LVGL 1280x720 (turned 90°), buffers in PSRAM
I (…) tab5-gps: listening: RX G7, TX G6, 115200 bauds
I (…) core5: ready: ST7123, microSD mounted
```

## 4. Carte microSD (facultative)

FAT32. CORE5 y crée `core5/config/prefs.txt` (Options), `core5/backup/`
(sauvegardes), `core5/logs/` (journaux) et lit les tuiles de carte de
`core5/maps` et `core5/cache` (docs/MAPS.md). Sans carte, tout fonctionne, mais
les réglages sont oubliés à l’extinction. La carte n’est jamais formatée par
CORE5.

## 5. Module GPS (M5Stack GPS v2.1)

- Interrupteurs du module : **2 et 7 sur ON**, tous les autres sur OFF.
- Liaison : la Tab5 reçoit sur **G7** et émet sur **G6**, 115 200 bauds, 8N1,
  NMEA 0183. Le firmware allume le **5 V du M5-Bus** au démarrage.
- Options › Système › GPS dit ce que fait le module : aucun module, recherche
  des satellites, position reçue (avec satellites et HDOP), ou muet. Le
  premier fix recentre la carte et le réticule GPS apparaît.
- Avec « Heure automatique » (Options › Horloge et heure), l’horloge suit
  l’heure UTC du GPS, dans le fuseau choisi.
- Sans GPS ni heure réglée à la main, l’horloge reste sur une heure fictive.

Le module se monte tablette éteinte.

## 6. Quoi tester, quoi me renvoyer

La liste détaillée est dans [VERIFICATION_TAB5.md](VERIFICATION_TAB5.md). En
priorité :

1. L’image : nette, dans le bon sens (si elle est à l’envers dans ta prise en
   main habituelle, dis-le : c’est une ligne à changer), couleurs justes.
2. Le doigt : chaque bouton répond là où tu touches, le défilement suit.
3. La fluidité : accueil, radar, carte, défilement des listes.
4. Options : rétroéclairage, veille, verrouillage, thème nocturne, clavier.
5. GPS : l’état dans Options › Système › GPS, le fix, la position sur la carte.

Renvoie-moi les lignes du moniteur (surtout celles en `W` et `E`) et une photo
de l’écran si quelque chose cloche.

## Construction hors ligne (sans le registre de composants)

Là où `components.espressif.com` n’est pas joignable, les pilotes peuvent être
fournis à la main : `IDF_COMPONENT_MANAGER=0`, et
`idf.py -D EXTRA_COMPONENT_DIRS=<dossier>` où `<dossier>` contient
`esp_lcd_ili9881c`, `esp_lcd_touch`, `esp_lcd_touch_gt911`, `esp_io_expander`,
`esp_io_expander_pi4ioe5v6408` (dépôt esp-bsp), `esp_lcd_st7123`,
`esp_lcd_touch_st7123` et `cmake_utilities` (dépôt esp-iot-solution). Sans le
gestionnaire, il faut ajouter `esp_lcd_touch` aux `REQUIRES` de
`esp_lcd_touch_st7123` et `esp_io_expander` à ceux de
`esp_io_expander_pi4ioe5v6408`. C’est ainsi que la construction a été vérifiée
(ESP-IDF v5.5.6).
