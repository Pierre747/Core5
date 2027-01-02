# Firmware Tab5

Le dossier `firmware/` construit CORE5 pour le **M5Stack Tab5** (ESP32-P4) avec
ESP-IDF. Les écrans et l’application sont exactement ceux du simulateur
(`src/ui`, `src/app`) ; seul ce qui touche la carte est propre au firmware
(`firmware/main/tab5_*.c`).

Ce document rassemble les notes techniques, version par version. Pour
installer et utiliser CORE5, voir le [README](../README.fr.md) et le
[documentation](../DOCUMENTATION.fr.md) ; pour les changements de
chaque version en bref, le [journal des versions](../CHANGELOG.fr.md).

## Ce qui tourne sur la Tab5

Tout est réel, aucune donnée simulée : écran 5" 1280 × 720 (tourné de 90°),
tactile, rétroéclairage, haut-parleur, batterie, caméra (lecteur de QR codes),
microSD ou mémoire interne, module GPS sur le M5-Bus, Wi-Fi par l’ESP32-C6 de
la Tab5, et le maillage MeshCore par le Unit C6L sur le port Grove (protocole
compagnon). Sans Unit C6L, les écrans restent vides (« NO MODULE »).

Les trois écrans livrés avec la Tab5 sont reconnus : ILI9881C + GT911 (premières
Tab5), ST7123 et ST7121 (Tab5 plus récentes).

Les sections 1 à 6 ci-dessous datent de la première bêta écran (0.3) : les
commandes restent justes, l’exemple de journal et la liste de tests sont
anciens.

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
- Depuis la 0.9.51, `src/app/meshcore_gps_hunt.c` cherche la ligne : M5-Bus
  (RX G7, TX G6) puis port Grove (RX G54, fil blanc depuis la 0.9.53 : un
  Unit GPS émet sur son UART_TX, le fil blanc ; la 0.9.51 et la 0.9.52
  écoutaient G53, le fil jaune, à tort ; rien n'y est piloté : la liaison
  radio relâche G53 et G54 tant que le GPS écoute ou a été trouvé là), à
  115 200, 38 400 puis 9 600 bauds, 2,5 s par essai ; deux phrases NMEA
  vérifiées suffisent à garder une ligne, 10 s de silence relancent la
  recherche sur la même ligne d'abord. Le 5 V (EXT_5V) alimente aussi le port
  Grove. Tests : `tests/test_meshcore_gps_hunt.c`.
- Options › Système › GPS dit ce que fait le module : aucun module, recherche
  des satellites, position reçue (avec satellites et HDOP), ou muet. Le
  premier fix recentre la carte et le réticule GPS apparaît.
- Avec « Heure automatique » (Options › Horloge et heure), l’horloge suit
  l’heure UTC du GPS, dans le fuseau choisi.
- Sans GPS ni heure réglée à la main, l’horloge reste sur une heure fictive.

Le module se monte tablette éteinte.

## 6. Quoi tester, quoi me renvoyer

La liste détaillée est dans [archive/VERIFICATION_TAB5.md](archive/VERIFICATION_TAB5.md). En
priorité :

1. L’image : nette, dans le bon sens (si elle est à l’envers dans ta prise en
   main habituelle, dis-le : c’est une ligne à changer), couleurs justes.
2. Le doigt : chaque bouton répond là où tu touches, le défilement suit.
3. La fluidité : accueil, radar, carte, défilement des listes.
4. Options : rétroéclairage, veille, verrouillage, thème nocturne, clavier.
5. GPS : l’état dans Options › Système › GPS, le fix, la position sur la carte.

Renvoie-moi les lignes du moniteur (surtout celles en `W` et `E`) et une photo
de l’écran si quelque chose cloche.

## Décisions de sécurité (adoptées le 9 décembre 2026)

Elles guident les étapes à venir ; rien de tout cela n’est encore en place dans
la bêta écran.

1. **Secrets dans la NVS chiffrée par HMAC** (clés CARTO et Geoapify, mot de
   passe Wi-Fi, clés de canaux). Le schéma HMAC d’ESP-IDF chiffre la NVS sans
   chiffrement de la flash ; il grave un seul bloc eFuse, de façon
   irréversible mais sans verrouiller la Tab5, qui reste reflashable par USB.
   Ce bloc n’est gravé qu’avec l’accord explicite du propriétaire, au moment
   de l’activer, avec la commande documentée ici.
2. **La carte microSD par défaut pour tout le reste** : tuiles et cache,
   réglages non sensibles, journaux, historique, images de mise à jour. Les
   secrets n’y vont qu’en sauvegarde chiffrée par une phrase de passe tapée à
   l’export et à l’import ; jamais en clair.
3. **Mises à jour signées en RSA-3072, sans secure boot matériel**
   (`CONFIG_SECURE_SIGNED_APPS_NO_SECURE_BOOT`) : la Tab5 refuse toute image
   non signée par la clé du projet, et revient à l’ancienne version si la
   nouvelle ne démarre pas (rollback d’ESP-IDF, sans eFuse). ECDSA est écarté :
   Espressif le déconseille sur le P4 (erratum ECDSA_DS-837 sur les révisions
   1.x). La clé privée est générée et gardée hors ligne par le propriétaire,
   avec une copie de secours ; elle n’entre jamais dans le dépôt ni dans la
   machine de compilation, et la signature se fait à part
   (`espsecure sign-data --version 2`, par `scripts/signer.fish`). **En place
   depuis la 0.9.20.**
4. **Pas de secure boot ni de chiffrement de la flash** pour l’instant. À
   reconsidérer seulement si CORE5 était installé sur des appareils confiés à
   d’autres personnes.

Dans tous les cas, aucune clé n’apparaît dans les journaux, même partiellement.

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

Depuis la 0.5.0 (Wi-Fi par l’ESP32-C6), le même dossier contient aussi
`esp_hosted` (3.0.10) et `esp_wifi_remote` (1.6.5), copiés depuis le registre
sous ces noms simples. Les options du Wi-Fi sont dans `sdkconfig.defaults` :
cible C6, bus SDIO, préréglage « M5Stack Tab5 » d’ESP-Hosted (broches 8 à 13,
reset sur GPIO 15), démarrage par CORE5 une fois le C6 alimenté (expandeur
0x44, P0), tampons lwIP/Wi-Fi et contextes TLS en PSRAM. Un `sdkconfig` déjà
généré garde ses anciennes valeurs : le supprimer pour qu’elles s’appliquent.

Ligne de reset du C6 : GPIO 15 est l’EN du C6, niveau haut = C6 en
marche, bas = C6 en reset (ESPHome : `active_high: true` ; ESP-Hosted 1.4.0
du firmware d’usine laisse aussi la ligne haute, son option
`RESET_ACTIVE_LOW` étant sans effet à cause d’un `#ifdef`). La 0.5.1 l’avait
inversée à tort. CORE5 garde sa propre fonction de reset à l’édition de
liens (`-Wl,--wrap=eh_host_port_reset_slave`, voir
`firmware/main/CMakeLists.txt` et `tab5_wifi.c`) pour journaliser le niveau
lu sur l’alimentation du C6 (expandeur 0x44, P0) et sur les lignes SDIO
avant, pendant et après le reset (`wifi: C6 check …`). Si une future version
d’ESP-Hosted renomme cette fonction, le remplacement ne s’applique plus sans
erreur de compilation : ces lignes disparaîtraient alors du journal. Le C6
est alimenté dès le début de `app_main`, comme dans le firmware d’usine.

## Depuis la 0.5.3

- **Mots de passe Wi-Fi** : `/sdcard/core5/wifi.bin`, chiffré en AES-256-GCM
  (`src/app/meshcore_wifi_file.c`, testé sur PC avec un faux chiffrement ;
  la clé AES vit dans la NVS de la Tab5, `core5`/`wifi_key`, créée au premier
  usage). Sans carte : mémoire vive. La NVS n'étant pas chiffrée (pas d'eFuse
  pour l'instant), qui a la Tab5 *et* la carte peut relire les mots de passe.
- **Heure réseau** : 5 s après chaque connexion Wi-Fi, SNTP
  (`fr.pool.ntp.org`, puis toutes les heures) ; `sntp_sync_time()` est
  remplacée pour appliquer l'heure dans le fil LVGL, Tab5 puis C6L
  (`meshcore_companion_request_clock`), seulement si l'heure est automatique.
- **Écrans bleus** : l'avertissement « underrun » du pilote DPI passe par
  `esp_rom_printf`, donc par l'UART0 seulement. `tab5_romlog.c` installe un
  second canal ROM qui recopie ces messages dans le journal USB et compte les
  underruns (ligne `display underruns`). Le DMA de l'écran (DW-GDMA) reçoit la
  priorité de lecture maximale sur le bus AXI.
- **Mémoire interne** : `MESHCORE_PSRAM_BSS` (`src/app/meshcore_attr.h`)
  place le modèle, le journal de bord et l'état de la carte en PSRAM
  (`CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY`), et ESP-Hosted y met ses
  tampons (`CONFIG_EH_HOST_PORT_DMA_PREFER_SPIRAM`) : environ 120 Ko d'internes
  libérés.

## Depuis la 0.6.0

- **Caméra avant** (`firmware/main/tab5_camera.c`) : capteur SC202CS sur le
  bus MIPI-CSI, détecté automatiquement comme dans le firmware d'usine ;
  `esp_video` sort du RGB565 1280×720 par l'ISP. Le PPA découpe le carré
  central : aperçu miroir de 225 px dans l'onglet Scanner, image de 450 px
  pour le décodage. La caméra ne tourne que quand le scanner est affiché.
  Tâche à pile en PSRAM (8 Ko, cœur 1), tampons vidéo en PSRAM.
- **QR codes** : bibliothèque quirc (`third_party/quirc`), enveloppée par
  `src/app/meshcore_qr_reader.c` ; un code vu en miroir est relu retourné.
  Les textes non imprimables ou trop longs sont refusés. Testé sur PC avec des
  codes générés (droits, miroir, bruités).
- **Emoji** : 172 emoji Noto (Apache-2.0) en 24 px (textes) et 36 px
  (clavier), images ARGB8888 en flash (≈ 1,26 Mo), affichées par la police de
  secours `imgfont` de LVGL : aucune RAM interne utilisée. Les variantes
  (FE0F, ZWJ, couleurs de peau) sont invisibles. Clavier : touche 😀, 6 pages
  de 30. Les champs Wi-Fi et carte n'ont pas la touche.
- **Recentrage GPS** (`src/app/meshcore_geo_filter.c`) : à l'arrêt
  (< 4 km/h), les positions sont moyennées ; le point affiché ne bouge que si
  la moyenne dérive de plus de la moitié du rayon de bruit (HDOP × 4 m, entre
  5 et 30 m). Deux sauts isolés sont ignorés, trois de suite valent un
  déplacement.
- **Rotation de l'écran** : après un transfert PPA perdu, la rotation passe au
  processeur puis le PPA est réessayé toutes les 15 s, 3 fois au plus.
- **Cause des transferts PPA perdus (0.9.26)** : le bogue matériel DIG-734
  du PPA (un petit dernier bloc échappe au comptage du DMA, qui n'envoie
  jamais sa fin). ESP-IDF 5.5.6 le contourne, mais mesure ce dernier bloc
  sur la zone non tournée ; pour une rotation de 90° il faut la zone tournée
  (corrigé dans la branche master d'ESP-IDF). Les premières pertes de tous
  les journaux jusqu'à la 0.9.25 (dont 477,378 94×145, la plus fréquente)
  ont toutes cette forme. `firmware/components/esp_driver_ppa` est une copie
  du pilote de la 5.5.6 avec la correction de master (voir son README ; à
  retirer avec une version d'ESP-IDF qui la contient). Une perte écrit
  désormais « small last unit (DIG-734) » si sa zone a encore cette forme.
- **0.6.1** : la priorité AXI 8 donnée au DMA2D en 0.6.0 faisait planter la
  Tab5 en quelques secondes (les caches du processeur, servis en dernier,
  dépassaient leur délai : « access fault » sur des adresses valides). Le
  DMA2D est remis à 0, écrit explicitement car un reset logiciel garde ces
  registres. Seul l'écran (DW-GDMA, lecture) garde la priorité 15.

## Depuis la 0.6.2

- **Horloge de la caméra** : 24 MHz sur GPIO 36 par le routeur d'horloge
  du P4 (SPLL 480 MHz ÷ 20, `esp_cam_sensor_xclk`), plus par LEDC : les
  minuteries LEDC du P4 partagent une seule source d'horloge et celle du
  rétroéclairage la tient déjà (0.6.1 : « timer clock conflict »). Si
  l'horloge ne démarre pas, la recherche du capteur est tentée quand même.
- **PPA après une perte** : le transfert perdu reste compté en attente dans
  son client (0.6.1 : « exceed maximum pending transactions »). Le nouvel
  essai ouvre un nouveau client ; l'ancien est libéré s'il a fini entre-temps.
- **Emoji partout où s'affichent des noms** : polices de menus (champ de
  message, contacts, canaux, titres de conversation) en 24 px, polices
  mono (nom du nœud en haut à droite, détails) et menus compacts en 16 px.
  Troisième taille d'images : 16 px (≈ 172 Ko de flash en plus).
- **Carte** : les appuis sur ses boutons (recentrer, zoom, fiche) ne
  remontent plus jusqu'à elle comme un toucher sur le fond (qui la
  recentrait 0,4 s plus tard à l'endroit du bouton).

## Depuis la 0.6.3

- **Options : une seule page qui défile.** Plus de tuiles Écran / Système /
  Mise à jour : la page de travail passe en mode sans cartes
  (`meshcore_workspace_set_cardless`) et les trois familles se suivent,
  chacune dans son cadre avec son bandeau de titre. Le bandeau fixe en haut
  nomme la famille en cours de lecture (suivi du défilement) ;
  `meshcore_settings_show_family()` fait défiler jusqu'à elle.
- **Caméra sans PPA** : en 0.6.2, la rotation PPA de l'écran s'est bloquée
  pour de bon 0,7 s après que la caméra s'est mise à utiliser le PPA aussi.
  L'aperçu (225 px, miroir) et l'image du décodeur (gris 360 px, un pixel
  sur deux) sont maintenant faits par le processeur. Journal : premier
  cadre reçu, puis le nombre d'images et de décodages toutes les 5 s.
- **IPA sans balance des blancs ni correction de couleur** : le réglage
  SC202CS demande des coefficients de matrice > 4, hors des limites de
  l'ISP des P4 avant la révision 3 (`ISP_LL_CCM_MATRIX_INT_BITS` 2). Le
  scanner lit en gris : seules l'exposition, le débruitage et la netteté
  restent.
- **Ombres portées** seulement avec les animations (PC) : le moteur logiciel
  recalcule le flou à chaque image, et les grands panneaux en avaient de 30
  à 40 px.

## Depuis la 0.9.25

- Version de test (14/12) : la première téléchargée par la 0.9.24 (programme
  en PSRAM). Si l'écran clignote encore pendant INSTALLER, la cause n'est pas
  (seulement) la suspension du cache : regarder alors dans le journal les
  lignes `underrun` du pont DSI, absentes jusqu'ici.
- Journal au démarrage : `program in the PSRAM: flash writes keep the cache
  on` (ou `program in the flash…`).

## Depuis la 0.9.24

- **Éclairs cyan pendant INSTALLER : la vraie cause.** La vidéo du passage
  0.9.22 → 0.9.23 (barre présente, verrou `io_lock` actif) les montre
  encore : ce n'était pas la collision dessin/téléchargement. Chaque écriture
  en flash appelle `cache_disable()` (`spi_flash_os_func_app.c`), qui
  suspend le cache de la mémoire externe ; le pont DSI ne reçoit plus
  l'image (le pilote DPI le dit : « the LCD display may already becomes
  blue »). `CONFIG_SPIRAM_XIP_FROM_PSRAM=y` : code et rodata copiés en PSRAM
  au démarrage (~4 Mo sur 22 Mo libres, environ 0,2 s de plus) ; une
  écriture sans projection de flash ouverte garde le cache (`OP_TYPE_MMAP_LOCK`).
  Le verrou de la 0.9.22 reste (il ne coûte rien). À vérifier sur la Tab5 :
  temps de démarrage, `perf` (le code se lit désormais en PSRAM, à 200 MHz
  au lieu de 40 MHz en flash), RAM interne, et surtout l'absence d'éclair
  à la prochaine mise à jour.
- **ENVOYER PAR USB** : `.txt` et `.log` en lignes `CORE5-FILE|`, les autres
  fichiers (`qr_vue.bmp`) en `CORE5-FILE64|` (base64, 57 octets par ligne,
  2 Mo au plus) ; la 0.9.22 envoyait l'image en lignes de texte et
  `core5_log.py` la rendait illisible. Le travail garde la liste des fichiers
  envoyés (nom, taille) : **EFFACER LES JOURNAUX ENVOYÉS** (CONFIRMER) les
  retire, une fois, chacun seulement si sa taille n'a pas changé.
- `core5_log.py --sd` : index `~/core5-logs/received.txt` (SHA-256 et nom),
  un fichier déjà reçu n'est pas réenregistré ; `--selftest` (test
  `core5_log_tool`).
- Journal : `restart asked by the Options (language, update or emergency
  wipe)` ; `sent logs erased: <n> file(s)`.

## Depuis la 0.9.23

- **Écran gardé allumé pendant une mise à jour** (`tick()` de
  `src/ui/meshcore_device.c`) : tant que `meshcore_device_install_progress()`
  est DOWNLOADING, CHECKING ou DONE, `lv_display_trigger_activity()` à chaque
  tour et `set_asleep(false)` ; ni veille, ni écran éteint, ni verrouillage.
  Journal : `update running: screen kept on`, puis `update over: sleep and
  lock as set`.
- Vidéo de Pierre (13/12) : éclairs cyan plein écran pendant le
  téléchargement de la 0.9.22 depuis la 0.9.21. C'est le code de la 0.9.21
  qui télécharge : le verrou de la 0.9.22 ne joue qu'à partir du passage
  0.9.22 → 0.9.23.

## Depuis la 0.9.22

- **Éclair cyan pendant INSTALLER** (vu sur la Tab5 en passant de la 0.9.20 à
  la 0.9.21, à chaque changement de pourcentage) : hypothèse d'un manque de
  débit PSRAM pour l'écran quand un rafraîchissement tombe pendant un bloc
  réseau + écriture flash. `tab5_ota.c` sérialise les deux : un verrou
  `io_lock`, pris par `render_event` (LV_EVENT_RENDER_START, 150 ms au plus,
  relâché à RENDER_READY) et par `io_begin()` autour de chaque
  `esp_https_ota_begin` / `get_img_desc` / `perform` / `finish` (attend 200 ms
  au plus la fin d'un dessin). `tab5_ota_attach(display)` dans `tab5_main.c`.
  Et moins de dessin : la barre bouge à chaque pourcent, le texte tous les 5 %.
  Non vérifié sur la Tab5.
- **Barre de progression** (`install_bar`, violette, 0–100 ; pleine pendant la
  vérification de la signature).
- **Journaux par USB** (`src/app/meshcore_log_export.c`) : ENVOYER PAR USB
  (Diagnostic) écrit sur la console, dans un fil, les fichiers ordinaires de
  `core5/logs` (64 au plus, triés) : `CORE5-FILE-BEGIN <nom> <octets>`,
  `CORE5-FILE|<ligne>` (repassée par `meshcore_logbook_clean`),
  `CORE5-FILE-END <nom>`, `CORE5-FILES-DONE <n>`. Lu par `core5_log.py --sd`
  et par la page de signalement.
- **Page de signalement** (`site/report/`, publiée sur
  `pierre747.github.io/Core5/report/`) : Web Serial dans le navigateur,
  redémarrage par RTS comme `core5_log.py`, ne garde que version, raison du
  démarrage, lignes E/W regroupées, rapport de plantage et lignes de problème
  des journaux de la microSD ; masque noms entre guillemets, IP, MAC, hex long,
  `key=`/`password=`. Rien ne part tout seul. Logique pure dans
  `report-core.js`, testée par `tests/report_core_test.mjs` (Node, test
  `report_page`).
- Journal : `logs sent over USB: <n> file(s)`.

## Depuis la 0.9.21

- **Effacement d'urgence** (`src/ui/meshcore_wipe_sheet.c`,
  `src/app/meshcore_wipe.c`) : appui long sur MAINTENIR POUR TOUT EFFACER
  (Écran et verrouillage), puis EFFACER. 1) `meshcore_model_request_wipe` :
  CMD_REMOVE_CONTACT pour chaque contact gardé par le C6L (20 s au plus) ;
  2) le crochet `wipe_prepare` de `tab5_main.c` coupe l'écriture de
  l'historique (même au redémarrage) et monte la mémoire interne si la
  microSD est utilisée ; `meshcore_wipe` supprime, dans un fil, `history/`,
  `cache/`, `logs/`, `backup/`, `keys.bin`, `wifi.bin`, `admin.bin` (1.2.0) et
  `config/seen_nodes.txt` des deux racines ; 3) redémarrage 2 s après.
  Restent : `config/prefs.txt`, `pin.txt`, `map.txt`, `lang/`, `maps/`,
  `battery.txt`, et les canaux du C6L.
- **Assistant de mise en route** (`src/ui/meshcore_setup.c`) : ouvert par
  `boot_done_now()` quand `setup_done` vaut 0 dans `prefs.txt`. Un
  `prefs.txt` sans cette ligne (avant 0.9.21) compte comme fait.
- Purge : les nœuds que la radio ne garde pas sont passés
  (`purge_send_next`), au lieu d'arrêter la purge en échec.
- Journal : `wipe: emergency wipe asked`, `wipe: radio: contacts removed`,
  `emergency wipe: history writes stopped`, `wipe: done: everything
  erased` ; `first start: set-up assistant`, `ui: set-up assistant done`.
- Vérifié sur la Tab5 : l'installation de la 0.9.21 par INSTALLER depuis la
  0.9.20 (journal de l'essai pas encore lu).

## Depuis la 0.9.20

- **Mise à jour sans terminal** : Options › Mise à jour › INSTALLER
  (`firmware/main/tab5_ota.c`, `esp_https_ota` dans une tâche à pile
  interne de 10 Ko, libérée à la fin). L'adresse doit être exactement
  `https://github.com/Pierre747/Core5/releases/download/<tag>/core5_tab5.bin`
  et la taille au plus 6 Mo (`meshcore_update_image_ok`) ; le client suit la
  redirection de GitHub, vérifie le certificat avec le paquet d'ESP-IDF,
  refuse un en-tête d'application autre que `core5_tab5`, écrit l'autre
  place par secteurs de 4 Ko, puis `esp_https_ota_finish` vérifie la
  signature RSA-3072 avec la clé du programme en cours.
- **Table des partitions** (`firmware/partitions.csv`) : `nvs` 16 Ko,
  `otadata` à 0xD000, `ota_0` et `ota_1` de 6 Mo, `storage` inchangé à
  0xC10000. Le premier passage se fait par USB avec `flash_args` (qui écrit
  aussi `ota_data_initial.bin`).
- **Retour automatique** (`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`, sans
  eFuse) : le premier démarrage après une mise à jour est « à l'essai » ;
  30 s après « ready », `esp_ota_mark_app_valid_cancel_rollback()` le garde.
  Un plantage ou un blocage avant, et le bootloader repart sur l'ancien.
- **Signature** : la compilation sort un programme non signé ;
  `signer.fish` (dans le paquet) le signe avec la clé du propriétaire, la
  vérifie, refait l'image complète et `SHA256SUMS.signe`. Un programme non
  signé tourne, mais refuse toute mise à jour par le Wi-Fi.
- Journal : `update: running from ota_0 …`, `… was refused at start-up`,
  `installation: 25 %`… `installation done`, `new program kept`.
- À vérifier sur la Tab5 : sous-débits de l'écran pendant l'écriture de la
  flash (le cache est suspendu à chaque secteur).

## Depuis la 0.9.19

- **Correctif : plus de faux nouveaux messages au démarrage** (signalé le
  13/12 sur la 0.9.18). L'historique remettait les anciens messages avec
  de nouveaux numéros : pastilles, bandeau « Nouveau message » et carillon
  les prenaient pour des messages arrivés. Ils reviennent maintenant lus
  (`restored` dans `meshcore_message_t`), sans bandeau ni son ; seuls les
  messages reçus pendant la session comptent comme nouveaux.
- **Écran de démarrage** (`src/ui/meshcore_boot_screen.c`) : le losange
  CORE5, la version, puis une ligne par étape (écran, stockage,
  haut-parleur, clés, module Wi-Fi, écrans, historique, GPS, radio LoRa),
  verte quand elle est faite, ambre quand le démarrage continue sans elle.
  Le rétroéclairage s'allume dès ce premier écran, vers 4 s au lieu de
  6 s ; l'écran disparaît 0,7 s après « ready ».
- **Options › Stockage › Contenu** (`src/ui/meshcore_storage_view.c`,
  `src/app/meshcore_storage_usage.c`) : ce que CORE5 garde par type (cache
  de carte, cartes permanentes, historique, journaux, sauvegardes, langues,
  réglages et clés), avec la place libre. VIDER (cache de carte), EFFACER
  (journaux) et GARDER LA DERNIÈRE (sauvegardes) demandent CONFIRMER. La
  mesure et le nettoyage tournent dans un fil à part, jamais dans la tâche
  de l'écran.
- Correctif carte : VIDER LE CACHE oubliait le dossier `osm`
  (OpenStreetMap, le fond par défaut) et effaçait le compteur du quota
  Geoapify (`quota.txt`) ; les deux sont corrigés.
- **Enquête écran (PPA, éclair cyan)** : au démarrage, une ligne de test
  vérifie que les messages ROM arrivent dans le journal USB (`ROM messages
  reach this log`) ; sinon un avertissement dit qu'un underrun n'y
  apparaîtrait pas. Le journal note aussi chaque page ouverte
  (`ui: page …`, `ui: Options …`) et toute image de plus de 250 ms
  (`slow frame`), pour relier un éclair ou une perte à ce qui était à
  l'écran.

## Depuis la 0.9.18

- **Pastille de non-lus sur les trois cartes de Messages** : CANAUX et
  ROOMS ont maintenant la même pastille rose que DM, avec le nombre de
  messages non lus à côté de leur compteur ; elle disparaît quand tout
  est lu.
- Historique : le journal dit quand les messages d'un canal reviennent
  (`history: 1 channel(s) back`), une fois le canal listé par le C6L.

## Depuis la 0.9.17

- **Carte DM de Messages** : comme CANAUX et ROOMS, elle compte les
  conversations (le nombre de messages directs ouverts), et les messages
  directs non lus s'affichent dans une pastille rose à côté du nombre
  (rien quand tout est lu). Avant, elle ne montrait que les non lus, ce
  qui prêtait à confusion.
- Historique : le journal dit aussi ce qui est gardé juste avant un
  RESTART (`history: kept before the restart …`).
- Packs de langue : la page ne signale un pack trop ancien que si des
  textes ont été ajoutés depuis (`MESHCORE_CORE5_TEXTS_VERSION`, à relever
  quand une version ajoute des textes).

## Depuis la 0.9.16

- **Historique des messages gardé** après un redémarrage, un flash ou une
  coupure : le C6L ne remet un message qu'une fois, CORE5 le garde
  lui-même. Un fichier par conversation dans `core5/history/` (la microSD,
  ou la mémoire interne de la Tab5 si elle a démarré sans carte), chiffré
  pour cette Tab5 (AES-256-GCM, la clé des mots de passe Wi-Fi) : la carte
  lue ailleurs ne montre rien. Écrit 5 s après le dernier changement, et
  avant un redémarrage demandé depuis les Options.
  - messages directs et rooms reviennent au démarrage ; les messages d'un
    canal reviennent quand le C6L liste ce canal (un canal supprimé entre
    temps ne revient pas) ; une conversation vidée ou supprimée perd son
    fichier ;
  - un message encore en envoi au moment du redémarrage revient « non
    reçu » (appui long pour le renvoyer) ;
  - l'heure des anciens messages vient de leur date : redatés dès que
    l'heure est connue (NTP ou GPS) ;
  - fichier refusé (autre Tab5, abîmé) : laissé tel quel, le journal le dit.
- **200 messages par conversation** au lieu de 20. L'écran montre les 50
  derniers ; MESSAGES PLUS ANCIENS en haut en ajoute 50.
- **Mise à jour des packs de langue** : un pack sur la carte a maintenant
  son bouton METTRE À JOUR (Options › Clavier et langue). Les packs disent
  pour quelle version de CORE5 ils ont été faits (`@version`) ; si celui en
  service est plus ancien que le firmware, la page le dit. Le pack en
  service mis à jour s'applique au redémarrage.
- Jauges de mémoire redessinées seulement quand un pourcentage change
  (léger scintillement signalé en 0.9.15 : chaque dessin est un transfert
  vers l'écran).

## Depuis la 0.9.15

- **Mémoire en jauges** (Options › Diagnostic, sous la batterie) :
  - TAB5 : un anneau par mémoire, la part libre en couleur. RAM interne à
    l'extérieur (son pourcentage libre au milieu, et le plus bas atteint
    depuis le démarrage), puis PSRAM, puis le stockage interne quand il
    sert (démarrage sans microSD) ;
  - MICROSD : la part libre de la carte, libre et total dessous, ou « Pas
    de microSD ».
  En rose sous 15 % libres. Relu à l'ouverture de la page, toutes les 10 s
  tant qu'elle est affichée, et dès que la carte part ou revient.
- Trace-route : le journal dit aussi s'il est revenu (`trace-route back,
  n hops, SNR back here …`), s'il n'est pas revenu à temps, ou pourquoi
  il n'est pas parti (pas de route connue, portée directe).

## Depuis la 0.9.14 (réseau)

- **500 nœuds gardés** au lieu de 32, comme la liste de contacts du
  firmware compagnon MeshCore ; modèle (environ 110 Ko) et lien radio
  (environ 21 Ko) en PSRAM. La liste des Contacts affiche les 40 premiers
  (réponses à la dernière découverte, puis les plus récents) et dit combien
  il en reste.
- **Recherche dans les Contacts** : un champ au-dessus de la liste filtre
  par nom (majuscules indifférentes) ou par début de clé en hexadécimal
  (« C005 »), avec la carte choisie (clients, répéteurs, rooms). Pendant
  la frappe, titres, boutons et cartes s'effacent pour laisser les
  résultats au-dessus du clavier.
- **Messages directs plus fiables** : un message direct sans accusé repart
  tout seul, jusqu'à 3 envois ; avant le dernier, la radio oublie la route
  qu'elle avait (CMD_RESET_PATH) et l'envoie en flood, comme l'application
  MeshCore. Toujours rien : il attend son destinataire et repart quand son
  annonce est entendue. L'appui long « Renvoyer » reste possible à tout
  moment et redonne trois essais.
- **Trace-route** (fiche d'un nœud, bouton TRACE-ROUTE) : la route que la
  radio garde vers le nœud (directe, n sauts, inconnue) est lue à nouveau,
  puis un paquet de trace (CMD_SEND_TRACE_PATH) suit cette route aller et
  retour ; chaque répéteur ajoute le SNR auquel il l'a reçu. La fiche
  affiche chaque saut par son nom quand un seul nœud connu porte ce début
  de clé, sinon en hexadécimal. Seuls les répéteurs relaient une trace :
  un client à portée directe n'a rien à tracer.
- Simulateur : routes fictives et trace-route ; le scénario « Réseau
  chargé » remplit les 500 places. La mémoire LVGL du simulateur passe à
  2 Mo (la Tab5 alloue en PSRAM).

## Depuis la 0.9.13

- **microSD retirée en marche** (journal 0.9.12 : Options › Stockage et
  sauvegardes figé, chien de garde des tâches) : la carte est vérifiée
  chaque seconde (CMD13, environ 1 ms). Retirée, elle est démontée tout de
  suite (seul l'emplacement 0 est libéré, le SDIO de l'ESP32-C6 continue),
  les appels de fichiers échouent sans attendre et les réglages restent en
  mémoire vive ; remise, elle est remontée (essai toutes les 5 s) et les
  réglages y sont réécrits. Une carte absente au démarrage ne change rien :
  la mémoire interne reste en service.
- Sauvegardes : la plus récente et la suivante se trouvent en une lecture
  du dossier, au lieu de jusqu'à 1998 vérifications de fichier ; un trou
  dans la numérotation n'est plus comblé.

## Depuis la 0.9.12

- **PPA en pause pendant la caméra** : dans le journal de la 0.9.11, le PPA
  s'est bloqué 120 ms après le démarrage de la caméra du lecteur QR (images
  MIPI-CSI et image de l'écran se partagent la PSRAM) et n'est plus revenu
  de la session. Le processeur tourne désormais les zones tant que la caméra
  filme, et le PPA reprend à l'arrêt de la caméra.
- La réponse de GitHub reste en anglais dans le journal série, quelle que
  soit la langue de l'interface.

## Depuis la 0.9.11

- **Mémoire interne quand il n'y a pas de microSD** : une partition
  `storage` (FAT avec répartition de l'usure, environ 3,9 Mo, de 0xC10000 à
  la fin de la flash) est montée sur `/flash` seulement sans carte. Elle
  reçoit tout ce que la carte recevait, sauf les tuiles : réglages
  (`core5/config/prefs.txt`, `map.txt`), code PIN, clés API et mots de
  passe Wi-Fi (scellés avec la clé de la puce, comme sur la carte), packs
  de langue, courbe de batterie, nœuds déjà annoncés, compteur Geoapify du
  jour, sauvegardes. L'export des journaux reste réservé à la carte
  (`core5_log.py` les lit par USB). Avec une carte, la carte reste la
  référence, comme décidé le 9 décembre ; rien n'est copié entre les deux.
- Formatée au premier démarrage sans carte. Ni le flash de l'application ni
  l'image complète (elle s'arrête à 4,1 Mo) n'écrivent dans cette zone ; la
  table de partitions change, la NVS ne bouge pas.
- Options › Outils dit « Dans la mémoire de la Tab5 (pas de microSD) ».

## Depuis la 0.9.10

- Titres des pages et cartes de Messages, Contacts, Options et Carte
  traduits par les packs (en espagnol : MENSAJES, CONTACTOS, CANALES, MD,
  SALAS…) ; le français garde les mots anglais d’avant (CHANNELS, DM, ROOMS).
- Redémarrage sans écran cyan : rétroéclairage coupé avant le redémarrage
  et tenu éteint dès le début du démarrage, jusqu’à la première image.

## Depuis la 0.9.9 (première version livrable : anglais américain)

- **L’interface est en anglais américain**, écrite dans le code
  (`_("…")`, `src/app/meshcore_i18n.h`). Les réglages d’usine suivent :
  clavier **QWERTY**, horloge **12 h** (AM/PM), y compris les heures des
  messages, de Ne pas déranger et de « Heure ». Un `prefs.txt` existant
  garde ses choix (AZERTY, 24 h…).
- **Langues en packs sur la microSD** : `core5/lang/<code>.lang`, lu au
  démarrage avant les écrans. Options › Clavier et langue › Langue :
  English (intégré), puis les packs de la carte, puis « GET Français » /
  « GET Español » qui téléchargent `lang/<code>.lang` du dépôt
  (`raw.githubusercontent.com/Pierre747/Core5/refs/heads/dev/core5/…`). Un
  pack est vérifié en entier avant d’être écrit (en-tête, UTF-8, mêmes
  conversions printf dans le même ordre, `%n` refusé) : un fichier d’une
  autre langue ou abîmé n’arrive jamais sur la carte. Le choix s’applique
  après un redémarrage (bouton REDÉMARRER sur la Tab5). Les packs sont
  aussi dans le paquet de flash, dossier `lang/` : les copier dans
  `core5/lang/` de la carte marche hors ligne.
- **Packs intégrés (0.9.27)** : `lang/fr.lang` et `lang/es.lang` sont
  aussi dans le firmware (`src/app/meshcore_lang_builtin.c`, une chaîne C
  par ligne, produit par `tools/i18n/embed.py` ; le test `lang_builtin`
  échoue s’il ne correspond plus à `lang/`). Après chaque `genall.py`,
  relancer `embed.py`. Au démarrage, le pack de la carte sert s’il est lu et
  que son `@version` vaut au moins `MESHCORE_CORE5_TEXTS_VERSION` ; sinon le
  pack intégré (journal : `language: fr pack (built in)` ou `(microSD)`).
  L’assistant de mise en route et Options proposent donc toujours English,
  Français et Español. Environ 200 Ko de flash.
- **Ancien réglage `language=fr`** : il reste ; une langue sans pack sur la
  carte ni pack intégré démarre en anglais (journal : `language: xx pack
  missing or unreadable, English used`).
- **Format d’un pack** (`lang/fr.lang`, `lang/es.lang`) : lignes `@code`,
  `@name`, `@decimal`, `@date` (jetons `{weekday} {month} {day} {dd} {mm}
  {year}`), `@version` (depuis la 0.9.16 : la version de CORE5 pour
  laquelle le pack est fait), puis des paires `msgid "anglais"` / `msgstr "traduction"`
  (échappements C). Les packs sont produits depuis les tables de
  traduction ; une paire refusée laisse le texte anglais.
- **Polices** : ñ Ñ ¿ ¡ viennent d’un supplément (`tools/fonts/supplement.py`,
  FreeType comme lv_font_conv, `--verify` compare 704 glyphes : 690
  identiques), chaîné après chaque police texte par
  `meshcore_typography.c`. Les polices générées ne changent pas.
- **Texte grand** (0.9.26, Options › Écran et verrouillage › Affichage ›
  Taille du texte) : des polices dessinées à leur taille, pas agrandies
  (corps 30 px, menus 27, sections 29, mono 13 et 18, micro 11), produites
  par `tools/fonts/large.py` (FreeType comme lv_font_conv, sans node ;
  `--check` compare) dans `src/ui/fonts/meshcore_large.c` (≈ 73 Ko de
  flash). Choisies au démarrage avant le premier texte
  (`meshcore_device_apply_text_size`) : un changement s’applique au
  redémarrage suivant. La barre de gauche s’élargit de 20 px, les
  raccourcis d’Options passent sur deux lignes et l’accueil prend les noms
  courts.
- **Fichiers** : les sauvegardes s’appellent `core5-backup-NNN.txt` et les
  journaux `core5-log-NNN.txt` ; les anciennes `core5-sauvegarde-NNN.txt`
  sont toujours lues (même numérotation). Le journal série et les traces
  de la carte sont en anglais.
- **Tests** : les anciens tests lisent l’interface en français (pack chargé
  avant `main`, `tests/support/meshcore_test_french.c`) ;
  `test_meshcore_english` parcourt chaque onglet et chaque page d’Options à
  1280 × 720 et 320 × 480 sans pack : aucun texte français.

## Depuis la 0.9.8

- **Ne pas déranger programmé** : Options › Notifications › « Programmé
  chaque jour », de 22:00 à 07:00 par défaut, réglable par demi-heure, à
  l’heure de la Tab5 (il faut une date : réseau ou GPS). Couper Ne pas
  déranger pendant la plage rend le son jusqu’à la fin de la plage ; la
  programmation reste. Ne pas déranger fait aussi taire le clic des touches
  (choix de Pierre). Le journal note le début et la fin.
- **Fuseau horaire automatique** : Options › Date et heure › « Fuseau
  d’après la position », activé par défaut. La position (GPS, fixe,
  pointée ou approximative) choisit parmi les fuseaux de la liste, d’après
  des contours simplifiés (`src/app/meshcore_tzauto.c`) : France et Europe
  à l’heure de Paris, Royaume-Uni et Irlande, Portugal, Madère et Canaries,
  Antilles, Guyane, Réunion, Nouvelle-Calédonie, Polynésie, est de
  l’Amérique du Nord. Ailleurs, et tout près d’une frontière, le fuseau
  reste tel quel. Ligne : `fuseau horaire : …, d’après la position`.
- **Courbe de batterie** : Options › Diagnostic › Batterie. Un relevé
  toutes les 5 min (dès que la date est connue), 24 h gardées dans
  `core5/battery.txt`, le temps sur le câble en vert, et l’autonomie
  estimée d’après la décharge des 3 dernières heures (30 min et 2 % au
  moins).
- **Code PIN** : Options › Écran et verrouillage › « Code PIN », 4 à 6
  chiffres, saisi deux fois. Demandé au démarrage et au déverrouillage
  (avec « Verrouillage après »). Après 5 erreurs, 30 s d’attente, doublée à
  chaque nouvelle série (5 min au plus). Gardé comme empreinte salée et
  étirée (SHA-256, 10 000 tours) dans `core5/config/pin.txt`, jamais en
  clair, jamais dans les journaux. Il protège l’écran, pas la microSD : en
  cas d’oubli, supprimer ce fichier depuis un ordinateur retire le code.

## Depuis la 0.9.7

- **Correctif : des clics manquaient hors du clavier.** Le journal de la
  0.9.6 montre que les clics étaient bien joués (50 pour 49 appuis), mais
  après une pause l'amplificateur venait seulement de s'allumer et avalait
  les 18 ms du clic. Sur le clavier, les touches se suivaient avec
  l'amplificateur déjà allumé. Désormais il s'allume dès que le doigt se
  pose, et un son attend 80 ms après l'allumage avant de partir (contre
  20 ms). Il reste allumé 3 s après le dernier son.
- **Écran : le PPA bloqué n'est plus relancé toutes les 15 s.** Une fois
  bloqué, chaque nouvel essai était perdu aussitôt (100 ms d'arrêt de
  l'image toutes les 15 s, 6 fois en deux minutes en 0.9.6). Un essai
  perdu en moins de 2 s double l'attente du suivant, jusqu'à 10 min ; le
  processeur tourne l'image en attendant. Ligne : `PPA lost again right
  after being tried: stuck, next try in N s`.

## Depuis la 0.9.6

- **Clic au toucher** : Options › Écran et verrouillage › Son › « Clic à chaque toucher »
  (coupé par défaut). Un petit son sec de 18 ms, fait dans le code (aucun
  enregistrement), distinct des carillons : un « tic » clair vers 3,4 kHz
  sur un souffle très court, plus discret que le carillon au même volume.
  Les touches du clavier cliquent dès l'appui ; les boutons, tuiles et
  interrupteurs au clic (pas en faisant défiler, pas sur la carte, ni sur
  un curseur ou un fond vide). Il suit le volume et l'interrupteur Sons,
  et reste audible en Ne pas déranger, qui ne coupe que les
  notifications. Passer l'interrupteur sur oui fait entendre le clic.
- **Haut-parleur** : l'amplificateur reste allumé 1,5 s après le dernier
  son, pour que les touches s'enchaînent sans attente ni « pop ». Un clic
  qui tomberait pendant un carillon est abandonné (en retard, il gênerait).
  Le journal compte les clics par 50 au lieu d'une ligne par son.

## Depuis la 0.9.5

- **Pincer pour zoomer** : deux doigts sur la carte. Écartés d'une fois et
  demie environ, un niveau de zoom en plus ; rapprochés d'autant, un en
  moins, autour du milieu des doigts. Les tuiles n'existent qu'à des
  niveaux entiers : le zoom avance par crans, pas en continu. Les deux
  doigts déplacent aussi la carte ensemble.
- **Deux doigts ne pointent plus de position** : la Tab5 lit maintenant
  tous les doigts posés (jusqu'ici, seulement le plus récent). Tout geste
  qui a eu deux doigts à un moment n'est ni un toucher (pas de position
  pointée, pas de double toucher) ni un appui long (pas de fiche).
- **Élan** : une carte lâchée en mouvement continue sur sa lancée et
  ralentit (0,7 s, 1 200 px au plus). Un doigt posé l'arrête, sans pointer
  de position. Lâchée après un arrêt du doigt (60 ms), elle reste où elle
  est. L'élan est animé même sur la Tab5, où l'interface ne l'est pas : il
  coûte un glissement, pas plus.
- **Journal** : `touch: two fingers on the panel (gesture N)` pour les trois
  premiers gestes à deux doigts, pour vérifier que l'écran les rapporte.

## Depuis la 0.9.4

- **Une carte sans aucune clé** : sans clé CARTO ni Geoapify, la carte
  montre « OpenStreetMap sombre », les tuiles d'OpenStreetMap assombries sur
  la Tab5 (fond presque noir, routes et textes clairs, teinte violette).
  « OpenStreetMap clair » est aussi proposé. Pas de téléchargement de zone
  ni de préchargement avec ce fond (règles de l'OSMF). Détails et
  conditions : `docs/MAPS.md`.
- **Position approximative sans clé** : sans clé Geoapify, elle vient de
  FreeIPAPI (gratuit, sans clé). Avec la clé, de Geoapify comme avant.
- **La position approximative dit pourquoi elle n'est pas demandée** :
  une ligne `position: position approximative non demandée : …` (réglage
  coupé, GPS, position fixe, hors ligne), une fois par raison.
- **Écran : le PPA retenté après chaque perte** : la 0.9.3 laissait le
  processeur tourner l'écran pour toute la session après trois pertes de
  transfert (4 pertes en deux minutes de carte). Le PPA est maintenant
  repris 15 s après chaque perte.

## Depuis la 0.9.3

- **Correctif : la 0.9.2 ne démarrait pas.** Six secondes après le
  démarrage, juste après la réponse de l'ESP32-C6, la Tab5 s'arrêtait sur
  une vérification de FreeRTOS (`configASSERT` dans
  `vPortExitCriticalMultiCore`, appelée par le suivi de la mémoire par
  tâche d'ESP-IDF pendant un `realloc`) et l'écran clignotait en cyan.
  `CONFIG_HEAP_TASK_TRACKING` est retiré, avec la ligne « held by » qu'il
  permettait. À la place, sous 70 Ko de RAM interne libre, une ligne
  `internal RAM low: … KB free, DMA-capable … KB (largest block … KB)` au
  plus toutes les 30 s. Le reste de la 0.9.2 est inchangé.

## Depuis la 0.9.2

- **RAM interne rendue par la carte** : le journal 0.9.1 finissait à 54 Ko
  libres (17 Ko au plus bas) après avoir parcouru la carte, et plus aucune
  tuile ne se téléchargeait (« DMA RAM low »). Une connexion de
  téléchargement gardée ouverte est maintenant fermée après 20 s sans
  requête. Les fils de fond (tuiles, téléchargements, vérifications) ont
  leur pile en PSRAM : 24 Ko de RAM interne chacun rendus. Quand la RAM
  interne passe sous 90 Ko, le journal disait quelles tâches la tenaient
  (`CONFIG_HEAP_TASK_TRACKING`) : retiré en 0.9.3, il bloquait le
  démarrage.
- **L'écran avant le travail de fond** : la tâche LVGL tournait en
  priorité 1, sous les fils qui téléchargent et décodent les tuiles
  (priorité 5) ; elle passe à 3, ces fils à 2.
- **Carte plus fluide** : LVGL dessine l'écran en bandes de 36 lignes et
  appelait le dessin de la carte pour chacune ; les noms des nœuds étaient
  mesurés à chaque bande (la moitié du temps d'une image). Placement des
  marqueurs et des noms calculé une fois par vue, chaque bande ne dessine
  que ce qui la traverse ; plus de fond peint sous les tuiles. Une tuile
  qui arrive ne redessine que les cases encore en attente, plus toute la
  carte ; le changement d'un nœud sans effet sur la carte (batterie,
  signal) ne la redessine plus. Pendant un glissement : les marqueurs
  seuls, les noms au lâcher. Mesure sur ordinateur (`callgrind`, 30 nœuds
  nommés, 24 tuiles) : -39 % d'instructions par image en glissant. Le
  journal donne toutes les 10 s : passages de dessin, tuiles copiées,
  redessins complets et partiels.
- **Position approximative par Internet** (Options › Système › GPS,
  allumée par défaut) : sans GPS ni position fixe, la ville de l'adresse
  Internet (Geoapify IP Geolocation, avec la clé Geoapify, un crédit par
  demande, une fois par session) s'affiche en zone d'environ 5 km avec
  « ZONE APPROXIMATIVE • VILLE ». Jamais envoyée sur le réseau maillé,
  jamais utilisée pour le radar ni les distances, jamais écrite sur la
  microSD ; le journal ne donne ni la clé, ni l'adresse, ni les
  coordonnées.
- **GPS en recherche dit** : la ligne d'état de la carte dit « GPS EN
  RECHERCHE (N VISIBLES) » au lieu de « GPS 0 SAT. », qui faisait croire
  à un GPS perdu.

## Depuis la 0.9.1

- **Interface agrandie retirée** : le 125 % de la 0.9.0 agrandissait une
  image déjà dessinée (4 pixels devenaient 5) ; sur la Tab5, traits
  crénelés et polices moins nettes. Le réglage et l'agrandissement par le
  PPA sont retirés ; une ligne `ui_scale` restée dans `prefs.txt` est
  ignorée. Les ajustements de mise en page pour les écrans plus petits
  restent, avec leurs tests en 1024 × 576. Un agrandissement net demanderait
  de dessiner l'interface directement plus grande : reporté.
- **Témoins dans la barre d'état** : une cloche barrée à droite de l'heure
  quand Ne pas déranger est actif, un nuage barré quand Hors ligne l'est.
  Vérifiés chaque seconde ; la barre n'est redessinée que s'ils changent. En
  1280 × 720 et en 320 × 480.

## Depuis la 0.9.0

- **Son des notifications** : un carillon à deux notes pour un message, trois
  pour un nouveau contact, une pour une nouvelle version, par le haut-parleur
  de la Tab5 (codec ES8388 en I2C 0x10, I2S MCLK G30 / BCLK G27 / LRCK G29 /
  DOUT G26, amplificateur NS4150B par la broche P1 de l'extension 0x43,
  allumé seulement pendant le son). Sons générés en code
  (`meshcore_sound`), volume par l'atténuation numérique du codec. Muet en
  Ne pas déranger et dans la conversation ouverte. Options › Notifications ›
  Son (Sons, Volume, ESSAYER) ; le clic à chaque toucher reste à faire.
  Séquence du codec reprise d'esp_codec_dev (es8388.c, Apache-2.0).
- **Vérification automatique des mises à jour** : une minute après le
  démarrage puis une fois par jour (de nouveau après une heure quand GitHub
  n'a pas répondu), seulement avec Internet et Hors ligne coupé. Une version
  plus récente : un bandeau « Nouvelle version disponible », une seule fois
  par version ; le toucher ouvre Options › À propos.
- **Radar à positions réelles** (Accueil) : les 12 nœuds entendus le plus
  récemment, à leur vrai cap (nord en haut) et leur vraie distance depuis la
  position GPS ou fixe de la Tab5, sur une portée choisie pour trois quarts
  d'entre eux (500 m à 500 km) ; les plus lointains et ceux sans position au
  bord, leur étiquette le dit. Sans position de la Tab5, tous au bord avec une
  note.
- **Interface agrandie (125 %)**, retirée en 0.9.1 : Options › Écran › Affichage. LVGL dessine
  en 1024 × 576 et le PPA agrandit chaque zone pendant la rotation (zones
  alignées sur 4 pixels, pas de raccord) ; repli processeur sans le PPA ;
  toucher ramené à l'échelle. Appliqué au redémarrage. Les écrans ont été
  vérifiés à 1024 × 576 (tests de mise en page et d'interactions). 150 %
  (852 × 480) demande encore une passe de mise en page.

## Depuis la 0.8.4

- **24 Ko de RAM interne rendus** : une vérification terminée (test
  d'Internet chaque minute, RECHERCHER) gardait la pile de son fil (24 Ko de
  RAM interne) jusqu'à la vérification suivante ; le journal 0.8.3 montrait
  106 puis 82 Ko libres après RECHERCHER. Le fil est maintenant récupéré dès
  que son résultat est lu.

## Depuis la 0.8.3

- **RECHERCHER dit pourquoi il ne peut pas vérifier** : il répondait « Pas
  d'accès Internet » aussi quand le Wi-Fi marchait mais que le mode Hors
  ligne (réglages rapides des Options, « aucune requête Internet ») était
  actif. Il distingue maintenant : Hors ligne actif, Wi-Fi non connecté,
  Internet qui ne répond pas, vérification d'Internet en cours. Le journal
  série note chaque demande et la réponse de GitHub (code HTTP).
- **Mémoire interne** : la liste des nœuds déjà annoncés (0.8.2) prenait
  11 Ko de RAM interne en tampons fixes ; ils sont maintenant pris le temps
  de lire ou d'écrire le fichier, dans la PSRAM.

## Depuis la 0.8.2

- **Écran de veille** (modèle A « Horloge », choisi par Pierre) : à la mise en
  veille, l'heure en grands chiffres, la date, et trois pastilles (messages
  non lus, nœuds entendus depuis une heure, radio et fréquence), à 10 % de
  rétroéclairage ; puis l'écran s'éteint après « Puis écran éteint après »
  (1, 5, 10, 30, 60 min ou jamais ; 10 min par défaut). L'ensemble se décale
  de quelques pixels chaque minute. Sans écran de veille, l'écran s'éteint
  tout de suite comme avant. Le premier toucher réveille sans rien
  déclencher ; Vision nocturne reste par-dessus (`meshcore_screensaver`,
  prefs `screensaver`, `screen_off`).
- **Options** : quitter l'onglet le ramène à ses tuiles ; on revient sur la
  vue générale, plus sur la dernière page ouverte.
- **Nœuds que la radio ne garde pas** : la radio envoie
  PUSH_CODE_NEW_ADVERT aussi pour un nœud que son ajout automatique laisse de
  côté (un répéteur, réglage manuel) ; elle ne l'enregistre pas, et il
  revenait « nouveau » à chaque démarrage. Il est maintenant marqué NON
  AJOUTÉ, sa fiche l'indique et propose **AJOUTER AUX CONTACTS**
  (CMD_ADD_UPDATE_CONTACT avec la clé complète de son annonce) ; une fois
  ajouté, la radio le garde et le bouton redevient celui des favoris.
- **Alerte « Nouveau contact »** une seule fois par nœud, redémarrages
  compris : la liste des nœuds déjà annoncés (préfixes de clé seulement) est
  gardée dans `core5/config/seen_nodes.txt` (`meshcore_seen`, 256 au plus).
  Le journal série nomme les nœuds entendus que la radio ne garde pas.
- **Image du lecteur QR** : `qr_vue.bmp` n'est plus l'image prise à 8 s
  (la 0.8.0 avait saisi la table avant que le T-Deck soit visé) mais la
  meilleure depuis l'ouverture : une où un code a été repéré, sinon la plus
  contrastée ; une seconde fois si un code est repéré après coup.

## Depuis la 0.8.1

- **Vérifier la mise à jour** (Mise à jour et à propos) : RECHERCHER lit les
  « Releases » GitHub de Pierre747/Core5 (api.github.com, sans compte,
  60 vérifications par heure) et compare la plus récente publiée (brouillons
  exclus, bêtas si « Proposer aussi les versions bêta ») à la version
  installée : à jour, plus récente, nouvelle version (avec sa date), aucune
  publiée, dépôt introuvable ou privé, limite atteinte. Rien n'est téléchargé :
  la mise à jour se fait encore par USB (`meshcore_update`, testé).
- **Satellites** : la barre d'état de la carte finit par « GPS 7 SAT. »
  (« 7 SAT. » sur 320 px), 0 sans fix, tant que le GPS est activé ; la
  section GPS d'Options affiche toujours « Satellites connectés : N
  (M visibles) ».

## Depuis la 0.8.0 (refonte des Options, étape 2 : options MeshCore)

Chaque option passe par une commande officielle du protocole compagnon
MeshCore (Unit C6L, firmware 1.19) ou ne concerne que la Tab5.

- **Annonce automatique** (Profil et annonces) : désactivée, ou toutes les
  1, 3, 6, 12, 24 h, diffusée à tout le réseau (CMD_SEND_SELF_ADVERT, flood).
  La première deux minutes après le démarrage de la radio ; une annonce à la
  main repousse la suivante (`meshcore_mesh_auto`).
- **Position dans les annonces** : aucune, approximative (arrondie à 0,01°,
  environ 1 km, sur la Tab5 : le firmware compagnon ne connaît que « aucune »
  et « partager »), exacte. Source : le GPS ou la position fixe, jamais un
  point touché sur la carte. CMD_SET_ADVERT_LATLON puis advert_loc_policy de
  CMD_SET_OTHER_PARAMS (les autres champs relus de SELF_INFO). La radio écrit
  ses réglages en flash : une position qui bouge est renvoyée après 50 m, au
  plus toutes les 10 minutes. « Aucune » efface aussi les coordonnées gardées
  par la radio.
- **Identifiants de chemin** (Radio LoRa) : 1, 2 ou 3 octets
  (CMD_SET_PATH_HASH_MODE, lu dans DEVICE_INFO, protocole 10+).
- **Relevé radio** : bruit de fond, RSSI et SNR du dernier paquet, temps
  d'antenne (CMD_GET_STATS, STATS_TYPE_RADIO), relu toutes les 5 s tant que la
  page est ouverte.
- **Favoris** : le bit 0 des drapeaux d'un contact MeshCore. La fiche d'un
  nœud (appui long sur sa ligne dans Contacts) l'ajoute ou le retire :
  CMD_GET_CONTACT_BY_KEY, puis CMD_ADD_UPDATE_CONTACT avec la fiche telle que
  lue (chemin, position, dates), seul le drapeau changé. Un favori est épargné
  par le nettoyage des contacts inactifs (et par la radio pleine).
- **Alerte nouveau contact** (Notifications) : bandeau quand la radio entend
  un nœud pour la première fois (PUSH_CODE_NEW_ADVERT) ; le toucher ouvre le
  nœud. Rien en mode Ne pas déranger.
- **GPS** : satellites visibles (GSV, tous systèmes) à côté des satellites
  utilisés, et heure UTC du module dans Position et carte. La première heure
  GPS règle aussi l'horloge du C6L (sans Wi-Fi, elle n'en avait pas d'autre).
- **QR codes** : après 8 s sans lecture, une image de ce que voit le
  décodeur est écrite une fois par ouverture du scanner dans
  `core5/logs/qr_vue.bmp` (microSD, écrasée à chaque fois).

## Depuis la 0.7.1

- **Fuite de mémoire corrigée** (journal 0.7.0, présente depuis la 0.6.9) :
  la vérification d'Internet, un fil d'exécution par minute, gardait sa
  connexion HTTPS ouverte (keep-alive, propre au fil) et ne la fermait
  jamais : environ 6 Ko de mémoire interne, 30 Ko de PSRAM et un socket
  perdus par minute (133 Ko libres au démarrage, 74 Ko au bout de
  4 minutes). Le transport HTTP a maintenant `release()`, appelé par tout
  fil qui se termine (vérification d'Internet, ouvriers des tuiles).
- **QR codes** : un décodage sur deux porte sur le centre du cadre en
  pleine résolution (zoom × 2, même image de 360 px, même coût) : un code
  petit ou lointain y a deux fois plus de pixels par module. Le journal dit
  toutes les 5 s ce que le décodeur a vu : codes repérés mais pas lus
  (et pourquoi) et la lumière de l'image (sombre / moyenne / claire).

## Depuis la 0.7.0 (refonte des Options, étape 1 : les tuiles)

- **Options en tuiles** (maquette B, choisie le 11 décembre) : en haut, cinq
  réglages rapides (Wi-Fi, GPS, vision nocturne, ne pas déranger, hors
  ligne), d'un appui ; dessous, douze tuiles, chacune avec son état
  (fréquence et facteur de la radio, réseau Wi-Fi, fuseau, thème et
  rétroéclairage…). Une tuile ouvre sa page, « ‹ OPTIONS » revient. Plus
  d'en-tête décoratif ni de cartes de famille : toute la hauteur sert aux
  réglages. Sur 320 × 480 : trois colonnes, noms courts, icônes seules en
  haut.
- **Sections redistribuées** : Profil et annonces (nom, clé publique,
  annonce), Radio LoRa, Contacts (ajout automatique, nettoyage), Notifications,
  Position et carte (GPS d'abord), Wi-Fi, Date et heure, Stockage et
  sauvegardes (réinitialisation dans une « zone de danger »), Écran et
  verrouillage, Clavier et langue, Diagnostic (appareil, journaux), Mise à
  jour et à propos.
- **Ne pas déranger** (nouveau, `dnd=` dans prefs.txt) : plus de bannière
  à l'arrivée d'un message ; les messages restent non lus dans Messages.
- **Masqués** tant que la Tab5 n'a pas le pilote : Bluetooth, son, recherche
  de mise à jour par Internet (leur code et leurs tests restent).
- Chaque réglage visible s'appuie sur une commande officielle du protocole
  compagnon MeshCore (CMD_SET_ADVERT_NAME, CMD_SET_RADIO_PARAMS,
  CMD_SET_OTHER_PARAMS, CMD_SET_AUTOADD_CONFIG…) ou ne concerne que la Tab5.
  Les options MeshCore suivantes (annonce automatique, position dans les
  annonces, taille des identifiants de chemin, favoris, alerte nouveau
  contact, relevé radio, heure GPS) arrivent à l'étape 2.

## Depuis la 0.6.12

- **Statut d'un répéteur, mesures d'un capteur, connexion à une room** :
  jusqu'ici ces demandes n'étaient pas branchées vers la radio (refus
  immédiat, « pas de réponse du nœud »). Un répéteur ou un capteur MeshCore
  ne répond qu'aux clients de sa liste d'accès : CORE5 ouvre d'abord une
  session invité (CMD_SEND_LOGIN, mot de passe vide, accepté quand le mot de
  passe invité du nœud est vide, son réglage par défaut), puis envoie
  CMD_SEND_STATUS_REQ (RepeaterStats : batterie, bruit, paquets, temps
  d'antenne, durée de fonctionnement) ou CMD_SEND_TELEMETRY_REQ (Cayenne
  LPP : tension, température, humidité, pression). La session est gardée
  pour les demandes suivantes. Délai d'attente : l'estimation de la radio,
  entre 4 et 30 s, plus 3 s. La connexion à une room envoie le mot de passe
  saisi.
- **Raison précise d'un échec** dans la fiche du nœud : pas de réponse dans
  le délai, connexion invité refusée (mot de passe demandé), nœud absent des
  contacts de la radio, module radio absent.

## Depuis la 0.6.11

- **La carte ne s'arrête plus de charger** (journal 0.6.10) : la mémoire
  interne se stabilise d'elle-même vers 54 Ko libres (les petites
  allocations la remplissent jusqu'à la réserve, c'est voulu), et le seuil
  de 56 Ko de la 0.6.9 bloquait alors tout nouveau téléchargement, pour
  toujours (« tile download waits »). La réserve de mémoire interne gardée
  pour le DMA (lien SDIO du C6, microSD, AES, piles de tâches) passe de 32
  à 64 Ko (`CONFIG_SPIRAM_MALLOC_RESERVE_INTERNAL`), et le seuil d'une
  nouvelle connexion descend à 24 Ko libres (bloc de 10 Ko).
- **Avis toujours journalisés** (`meshcore_notice`) : « carte: réglages
  relus de la microSD » et « réglages enregistrés » apparaissent dans le
  journal de la Tab5 (les traces de la carte y sont coupées).

## Depuis la 0.6.10

- **Réglages de la carte gardés** (`core5/config/map.txt`, sans aucune
  clé) : fond choisi, cache, rayon, zooms, GPS, position fixe. Jusqu'à la
  0.6.9 ils restaient en mémoire vive : chaque redémarrage revenait sur
  Geoapify Dark Matter, et une clé CARTO semblait perdue (« clé API
  absente »). Relus dès que la microSD est connue, avant les écrans : le
  bon fournisseur et sa clé servent dès la première tuile. Écrits à chaque
  changement, seulement s'ils ont changé. Mêmes lignes que la partie
  `[map]` des sauvegardes (`meshcore_map_config_write`/`_set`).
- **Fond par défaut selon la clé** : tant qu'aucun fond n'a été choisi,
  les tuiles de la microSD d'abord, puis le fournisseur dont la clé est
  enregistrée (une clé CARTO seule donne CARTO Dark Matter).
- **Wi-Fi plus rapide sur un réseau connu** (journaux 0.5.3 à 0.6.8 :
  adresse IP entre 16 s et 2 min après le démarrage) :
  - le dernier réseau rejoint est demandé directement au démarrage et
    après une coupure, sans balayage préalable (3 s) ; balayage aussitôt
    s'il est introuvable ;
  - un réseau connu qui échoue (la première tentative après le démarrage
    du C6 échoue souvent, raisons 2 et 202) est redemandé 1,5 s plus tard,
    deux fois, toujours affiché « Connexion… », avant l'attente habituelle
    de 10 s et plus ; un mot de passe tapé et refusé reste dit tout de suite ;
  - le réseau rejoint passe en tête de la liste (rien n'est écrit s'il y
    est déjà, ni à chaque connexion) ;
  - le canal vu au balayage est donné au C6, qui commence par lui ;
  - le réveil du C6 (environ 2 s d'attente dans sa tâche) se fait pendant
    la construction des écrans (environ 4 s) au lieu d'après.

## Depuis la 0.6.9

- **Relais entendus pour un message de canal** (`src/app/meshcore_packet.c`,
  `test_meshcore_packet`) : la Tab5 recalcule le paquet MeshCore exact du
  message envoyé (AES-128 et HMAC-SHA256 du canal, vecteurs FIPS-197,
  RFC 4231 et trois messages chiffrés par la bibliothèque `cryptography`).
  Le Unit C6L transmet chaque paquet qu'il entend (`PUSH_LOG_RX_DATA`) ;
  quand un répéteur renvoie notre message, le paquet a le même contenu : la
  bulle affiche « diffusé ✓ • relayé N fois » et garde le chemin des trois
  premiers relais (pour le trace-route à venir). Rien entendu en 30 s :
  cadre rouge, « aucun relais entendu • appui long pour renvoyer ».
- **Appui long sur n'importe quel message** (DM, canal, reçu ou envoyé) :
  RENVOYER (DM non reçu, message de canal non relayé) et SUPPRIMER (deux
  touches en moins de 3 s : « Confirmer »). Supprimer n'efface que la Tab5.
- **Plus de pied de page** : sa place va aux pages, qui descendent jusqu'au
  bas de l'écran (8 px de marge), la carte jusqu'au bord. Le petit
  « MC / UI-LAB » du rail disparaît aussi.
- **Plus de curseur carré** au bout de la ligne « NETWORK / … » des pages.
- **Curseur de saisie bien visible** dans tous les champs (messages, canal,
  nom, Wi-Fi, clés de carte) : barre claire de 3 px, lettre sous le curseur
  sur fond violet, fixe (ne clignote plus).
- **Mémoire interne pendant les téléchargements de tuiles** (journal de la
  0.6.8 : mémoire interne épuisée vers 66 s, échecs microSD, SDIO du C6 et
  TLS, images jusqu'à 570 ms) : un seul téléchargement à la fois sur la
  Tab5, connexion HTTPS gardée ouverte vers le même serveur (une négociation
  TLS au lieu d'une par tuile), et aucune nouvelle connexion sous 56 Ko
  libres (ou un bloc de moins de 20 Ko) : la tuile attend. Le journal donne
  la mémoire interne toutes les 10 s (« memory: internal … »).

## Depuis la 0.6.8

- **Nœuds MeshCore sur la carte** (`src/ui/meshcore_map_nodes.c`) : la
  position annoncée par chaque nœud (contacts de la radio, nœuds entendus
  par une annonce ou une découverte), jamais estimée. Compagnon : disque
  cyan ; répéteur : losange ambre ; room : carré vert ; capteur : triangle
  rose ; inconnu : disque gris. Creux : entendu mais pas dans les contacts ;
  estompé : pas de nouvelles depuis un jour. Noms à côté, sans se
  chevaucher (pas de noms sous le zoom 9 quand plus de 12 nœuds).
- **Fiche d'un nœud** au toucher (la vue ne bouge pas) : type et nom,
  coordonnées (COPIER), entendu il y a…, distance depuis ta position, SNR,
  batterie, « pas dans tes contacts ». Elle se place au-dessus quand le nœud
  est en bas, suit le modèle et se ferme si le nœud disparaît.
- **Plus de textes de démonstration sur la Tab5** : le pied de page dit d'où
  viennent les données (« DONNÉES RÉELLES • UNIT C6L CONNECTÉ », « AUCUN
  MODULE RADIO CONNECTÉ »…) ; « SIMULATEUR PC • DONNÉES DE DÉMONSTRATION »
  seulement dans le simulateur. Les sous-titres des pages ne parlent plus de
  simulation. La Tab5 n'a jamais utilisé de données simulées : tout vient du
  Unit C6L.

## Depuis la 0.6.7

- **Clés API sur la microSD** : `core5/keys.bin`, scellé en AES-256-GCM
  comme `core5/wifi.bin` (`src/app/meshcore_keys_file.c`,
  `test_meshcore_keys_file`) ; relues à chaque démarrage. Sans carte :
  mémoire vive, comme avant.
- **Clé de scellement dérivée de la puce** (`firmware/main/tab5_secrets.c`) :
  SHA-256 d'un libellé, de l'identifiant unique 128 bits (eFuse
  `OPTIONAL_UNIQUE_ID`, lecture seule) et de l'adresse MAC d'usine. Elle
  survit à toute mise à jour, image complète comprise (qui efface la NVS).
  Une carte lue ailleurs ne montre rien ; la Tab5 et sa carte ensemble
  permettent toujours de lire, comme avant avec la clé en NVS non chiffrée.
  Un fichier scellé par la 0.6.6 (clé NVS) est ouvert une fois avec
  l'ancienne clé puis rescellé. Le libellé (« C5WF », « C5KY ») est
  authentifié : un fichier ne peut pas passer pour l'autre.
- **Options › Outils › Données de la microSD** : ce que la carte contient
  (clés, réseaux, lisibles ou non par cette Tab5) et RÉCUPÉRER, qui relit
  les deux fichiers sans redémarrer.
- **MODIFIER une clé** rouvre la clé enregistrée (masquée, l'œil l'affiche),
  curseur à la fin ; refermée sans changement, rien n'est demandé.
- **Majuscules verrouillées** : Maj deux fois en moins de 0,45 s ; la touche
  s'allume ; Maj à nouveau (ou quitter les lettres) les déverrouille.
- **Clé refusée** : le message dit ce que le fournisseur a répondu (CARTO
  répond comme sans clé à une clé inconnue).

## Depuis la 0.6.6

- **Clavier : page « #+= »**, ouverte depuis « ?123 » (touche en tête de la
  troisième rangée) : tous les signes ASCII qui manquaient (`_ [ ] { } < >
  | \ ^ ~ = + * % $ ' " ; ``), l'apostrophe ASCII comprise (les lettres
  gardent ’), puis ° § ± … • · “ ” –. « ?123 » gagne `_`. Tout caractère
  ASCII imprimable se tape, en AZERTY, QWERTY et QWERTZ
  (`test_meshcore_device_ui`).

## Depuis la 0.6.5

- **Clavier** : chaque appui et chaque relâchement redessinaient tout le
  clavier (1280 × 320, ~150 ms par image sur la Tab5 en 0.6.4). L'objet
  clavier n'a plus de style « pressé » ; la touche appuyée est colorée au
  moment de son dessin (`LV_EVENT_DRAW_DSC_BEGIN`) et seule elle est
  redessinée : environ 40 000 pixels à l'appui, 13 000 au relâchement
  (mesuré sur PC, bandes de 36 lignes). Test : `test_meshcore_device_ui`.
- **Tactile** : une tâche lit l'écran tactile toutes les 10 ms (au lieu
  d'une lecture par image, ~22 par seconde) et met appuis et relâchements
  dans une file (`src/app/meshcore_touch.c`) que LVGL vide en entier ; une
  frappe rapide n'est plus perdue entre deux images. Avec deux doigts, le
  dernier posé l'emporte, l'autre est ignoré jusqu'à ce qu'il se lève.
  Sans doigt, la ligne INT évite les lectures I2C. Test : `test_meshcore_touch`.
- **Caméra** : esp_video vide ses files de tampons au STREAMOFF ; ils sont
  remis en file avant chaque STREAMON (0.6.4 : viseur noir dès la deuxième
  ouverture). Toucher le bord de l'écran près de la caméra ne ferme plus
  le scanner (FERMER ou Échap).

## Depuis la 0.6.4

- **Radio LoRa : préréglages MeshCore.** MODIFIER ouvre la liste des 27
  préréglages de l'appli MeshCore (`src/app/meshcore_radio_presets.c`,
  API `api.meshcore.nz/api/v1/config`), celui en usage marqué ; la
  puissance reste réglable. Un réglage hors liste est nommé en tête.
- **Caméra** : couper la balance des blancs empêchait le pipeline de se
  créer (0.6.3 : « failed to detect IPA name=esp_ipa_awb »). Le réglage
  IPA est maintenant `firmware/camera/sc202cs_core5.json` : celui
  d'Espressif avec une matrice de couleur neutre, dans les limites (±4) de
  l'ISP des P4 v1.x, comme Espressif le fait pour le SC2336 sur ces puces.
- **Défilement** : bandes de 36 lignes (24 si la RAM interne manque) et le
  cadre de l'appli (barre du haut, pied) dessiné seulement dans les bandes
  qui le croisent : environ un quart de calcul en moins par image d'Options
  (mesuré sur PC avec callgrind, configuration LVGL de la Tab5).
- **Annonces visibles** : sur l'accueil, ANNONCER garde 1,8 s un balayage,
  des ondes et un contour qui gonfle, puis un éclair ; dans Contacts,
  ADVERTISE reste animé 1,8 s au moins (la radio envoie l'annonce en
  quelques millisecondes).

## Horloge de la Tab5 (RX8130CE, 0.9.51)

- Sur le bus I2C interne (G31/G32), adresse 0x32 ; `firmware/main/tab5_rtc.c`,
  registres dans `src/app/meshcore_rtc.c` (tests : `tests/test_meshcore_rtc.c`).
- Lue juste après `tab5_board_init()` : si le drapeau VLF est à 0 et l'heure
  après le 01/01/2025, elle règle l'horloge système (UTC). La RAM utilisateur
  (20h-23h) garde la source : « C5 » + 1 (GPS/réseau) ou 2 (à la main) ;
  seule une heure sûre est donnée au C6L.
- Écrite à chaque heure GPS ou NTP, et à chaque réglage à la main, seulement
  si elle est décalée de 2 s ou plus : STOP, heure, VLF effacé, source, reprise.
  Aucun autre registre n'est touché (ni charge, ni sortie FOUT).

## Administration des répéteurs (1.2.0)

- **Connexion admin** : `CMD_SEND_LOGIN` (26) avec le mot de passe, comme la
  connexion invité ; l'octet 1 de `PUSH_LOGIN_SUCCESS` est `is_admin`
  (le répéteur l'envoie dans sa réponse, le compagnon le recopie). À 0 : droits
  invité seulement, signalés comme tels (`MESHCORE_ADMIN_FAIL_NOT_ADMIN`).
  La session est gardée comme pour les statuts (`c->logged`).
- **Commande** : `CMD_SEND_TXT_MSG` de type `TXT_TYPE_CLI_DATA` (1), l'heure
  de la radio et le préfixe de clé ; `RESP_SENT` donne l'attente (bornée de
  4 à 30 s, plus la marge). Le répéteur ne répond qu'à un client admin ; sa
  réponse arrive comme un message direct de type 1, ramassée par
  `SYNC_NEXT_MESSAGE`, et va dans la console (`meshcore_model_admin_reply`),
  jamais dans une conversation. `reboot` ne répond jamais : son délai écoulé
  compte comme fait, la session est perdue.
- **Modèle** : `meshcore_admin_t` (un répéteur à la fois), 16 lignes
  commande / réponse en anneau ; le mot de passe ne reste dans le modèle que
  jusqu'à son envoi (effacé par `meshcore_model_take_admin`).
- **Mots de passe retenus** : `src/app/meshcore_admin_file.c`,
  `core5/admin.bin` : « C5AD », version 1, 16 fiches (préfixe de 6 octets,
  ordre d'usage, mot de passe de 15 caractères ASCII imprimables au plus)
  scellées en AES-256-GCM avec `tab5_secrets_cipher("C5AD")`. Fichier
  refusé (autre Tab5, abîmé) : laissé tel quel jusqu'au prochain
  enregistrement. Sans stockage ni clé : mémoire vive. Tests :
  `test_meshcore_admin_file`, `test_meshcore_companion` (`test_admin`),
  `test_meshcore_contacts`.
- **Interface** : `src/ui/meshcore_admin_sheet.c`, construite à la première
  ouverture depuis la fiche d'un répéteur. Le simulateur a une console de
  répéteur (`meshcore_sim.c`, `sim_admin`) : « wrong » est refusé,
  « guest » ne donne que les droits invité.

## Partage de position (1.2.2)

- `meshcore_geo_find` (`src/app/meshcore_geo.c`) : cherche des coordonnées en
  degrés décimaux dans un texte libre. Chaque début possible (chiffre, signe,
  N/S), la plus longue sous-chaîne d'abord (71 octets au plus), jamais coupée
  au milieu d'un mot ou d'un nombre, puis `meshcore_geo_parse`. Il faut au
  moins deux nombres à 3 décimales et un à 4 : une heure, un prix, un SNR ne
  sont pas pris pour une position.
- `src/ui/meshcore_messages.c` : touche 📍 du composeur (`where_clicked`),
  d'après `meshcore_map_position` ; GPS, position fixe ou pointée seulement
  (jamais l'approximative), écrite par `meshcore_geo_format_copy` comme
  COPIER. Une ligne au-dessus du champ (6 s) dit laquelle. Cachée pendant la
  connexion à un salon (le champ est un mot de passe).
- Bulles : **SUR LA CARTE** quand `meshcore_geo_find` trouve ; la touche
  (`position_clicked`) ferme le clavier puis `meshcore_map_show_path` avec un
  chemin à 0 saut qui finit sur le point (nom de l'expéditeur, « toi » pour
  les miens). La carte ajoute la distance sous le titre quand ta position est
  connue.
- Corrigé au passage : ouvrir la carte depuis les messages avec le clavier
  ouvert faisait calculer au tabview un onglet 5 (hors limites) ; le clavier
  se ferme d'abord (aussi pour « Chemin sur la carte »).
- Tests : `test_meshcore_geo`, `test_meshcore_messages` (1280×720 et
  320×480), `capture_docs` (position-share, position-map).

## Pointage d'antenne (1.2.1)

- `src/app/meshcore_pointing.c` : une mesure = `meshcore_model_request_trace`
  vers le répéteur ; à la réponse, `snr_quarter_db[0]` (le premier répéteur
  a entendu notre radio : sens montant) et `snr_quarter_db[hops]` (notre radio
  a entendu le retour : sens descendant), puis `CMD_GET_STATS` (relevé radio)
  pour le RSSI du dernier paquet reçu, la réponse en principe. Une mesure à
  la fois, la suivante 2,5 s après la fin de la précédente ; un trace déjà en
  cours (fiche d'un nœud) : nouvel essai 0,5 s plus tard. 40 mesures gardées.
- Niveau du bip (0 à 4) sur le sens le plus faible : −7,5 / −2,5 / +2,5 /
  +7,5 dB ; notes `MESHCORE_SOUND_POINT_0..4` (mi5, la5, do#6, mi6, la6, 90 ms),
  jouées avec `force` (entendues en Ne pas déranger, pas à volume 0).
- `src/ui/meshcore_pointing_sheet.c`, construite à la première ouverture ;
  minuterie LVGL de 250 ms, en pause quand la fenêtre est fermée.
- Voisins de l'administration : au-delà de 30 jours, l'âge renvoyé par le
  répéteur (compté sur sa propre horloge) n'est plus affiché (vu sur un vrai
  répéteur : tous les voisins à « 46 jours », l'ancien plafond).
- Tests : `test_meshcore_pointing`, `test_meshcore_sound`,
  `test_meshcore_contacts`.
