# Développer CORE5

[English](../en/development.md) · **Français** · Retour au
[README](../../README.fr.md)

CORE5 est écrit en C99 avec LVGL. Les écrans (`src/ui/`) et l'application
(`src/app/`) sont les mêmes dans le simulateur sur ordinateur et dans le
firmware de la Tab5 ; seul ce qui touche la carte électronique vit dans
`firmware/main/tab5_*.c`. Les règles du projet sont dans
[AGENTS.md](../../AGENTS.md) ; les limites matérielles de la Tab5, auxquelles
confronter chaque proposition, dans [CONTRAINTES_TAB5.md](../CONTRAINTES_TAB5.md).

## Récupérer les sources

```sh
git clone --recursive https://github.com/Pierre747/Core5.git
cd Core5
git checkout dev/core5
```

Les sous-modules `lvgl/` et `FreeRTOS/` doivent être aux révisions
enregistrées (`git submodule update --init --recursive`). Les polices générées
sont dans le dépôt : ni npm ni les polices du système ne sont nécessaires pour
compiler.

## Le simulateur

Prérequis : un compilateur C, CMake, un outil de construction (make ou Ninja)
et SDL2 avec ses en-têtes. Python 3 lance le test UTF-8/NFC. Validé sous
CachyOS Linux ; la prise en charge Windows et macOS héritée du port amont
n'est pas validée.

```sh
cmake -S . -B build
cmake --build build -j 4
ctest --test-dir build --output-on-failure
./bin/main
```

Dans VS Code, ouvre `simulator.code-workspace`, choisis **Debug LVGL demo
with gdb** et appuie sur **F5**.

La résolution logique est toujours 1280 × 720, comme la Tab5. Pour une
fenêtre plus petite : `-DMESHCORE_SIMULATOR_ZOOM=0.75` à la configuration
(`1.0`, `0.75` ou `0.5`), ou au lancement
`MESHCORE_SIMULATOR_ZOOM=0.75 ./bin/main`.
`MESHCORE_SIMULATOR_SIZE=320x480 ./bin/main` montre la mise en page compacte,
que les tests gardent fonctionnelle.

### Souris et clavier

Le simulateur reproduit l'écran tactile :

- la **molette** (ou deux doigts sur un pavé tactile) fait défiler la zone
  sous le pointeur ; sur la carte, elle zoome. Maj + molette : défilement
  horizontal ;
- le **clic gauche maintenu et glissé** fait défiler comme un doigt, même en
  partant d'un bouton (qui n'est alors pas déclenché) ; la barre de
  défilement se saisit ;
- **Échap** ferme le panneau, le menu ou l'éditeur du dessus (avec une
  confirmation si du texte saisi serait perdu) ; un clic en dehors le ferme
  aussi ;
- le clavier de l'ordinateur écrit dans le champ ouvert ; **Ctrl+V / C / X /
  A**, les flèches, Début, Fin et Maj marchent comme d'habitude, avec le
  presse-papiers du système ;
- les champs sensibles (clés API, mot de passe Wi-Fi, clé de canal, mot de
  passe de room) sont masqués, avec un œil pour les afficher ; copier et
  couper y sont refusés ;
- **F2** et **F3** : accusés perdus et QR code de démonstration.

Le simulateur utilise des données de maillage inventées ; la Tab5 jamais.

### Diagnostic de la carte

`MESHCORE_MAP_DEBUG=1 ./bin/main` suit chaque étape de la carte dans le
terminal (fond, requêtes, codes HTTP, décodage, cache), sans jamais écrire une
clé. `./bin/core5_map_probe carto` (ou `geoapify`) teste une vraie tuile avec
ta clé, saisie sans écho. Voir [MAPS.md](../MAPS.md).

## Tests

`ctest` lance une soixantaine de tests : modèle et protocole compagnon,
historique, stockage, cartes, chaque écran en 1280 × 720 et 320 × 480,
interactions et rendu. Chaque changement arrive avec ses tests.

AddressSanitizer et UndefinedBehaviorSanitizer tournent dans un dossier de
construction à part, pour laisser `build/` et F5 intacts :

```sh
cmake -S . -B build/sanitizers \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DLV_BUILD_CONF_PATH=tests/lv_conf_sanitizers.h \
  '-DCMAKE_C_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' \
  '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' \
  '-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined'
cmake --build build/sanitizers -j 4
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 \
  ctest --test-dir build/sanitizers --output-on-failure
```

Captures de chaque écran : `build/tests/capture_vector_v3 <dossier>` écrit
des fichiers BMP (en français ; `CORE5_TEST_LANG=en` pour l'anglais). Les
images de la documentation en viennent.

## Le firmware de la Tab5

### ESP-IDF, une fois

ESP-IDF **v5.5.6**. Sous Arch ou CachyOS :

```sh
sudo pacman -S --needed git wget flex bison gperf python cmake ninja ccache dfu-util libusb
mkdir -p ~/esp && cd ~/esp
git clone -b v5.5.6 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf && ./install.sh esp32p4
```

Puis dans chaque terminal qui compile : `. ~/esp/esp-idf/export.sh`
(`export.fish` avec Fish).

### Compiler et flasher

```sh
cd firmware
idf.py set-target esp32p4     # la première fois seulement
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

La première compilation télécharge les pilotes d'écran, de tactile et du
Wi-Fi (`main/idf_component.yml`). `Ctrl+]` quitte le moniteur. Sans accès au
registre de composants, les pilotes peuvent être fournis à la main : voir
« Construction hors ligne » dans [FIRMWARE_TAB5.md](../FIRMWARE_TAB5.md).

Le firmware est construit pour les ESP32-P4 de révision 1.x. Pour une puce de
révision 3.x, mets `CONFIG_ESP32P4_SELECTS_REV_LESS_V3=n` dans
`firmware/sdkconfig.defaults`, supprime `firmware/sdkconfig` et recompile.

### Un paquet comme ceux des Releases

Le paquet d'une version contient `bootloader/bootloader.bin`,
`partition_table/partition-table.bin`, `core5_tab5.bin` et `flash_args` du
dossier de construction, l'image complète
(`esptool --chip esp32p4 merge-bin -o core5-complet.bin @flash_args`), les
packs de langue `lang/*.lang`, `tools/core5_log.py` et un `SHA256SUMS` de
tous ces fichiers. La version affichée au démarrage est le commit Git :
compiler après le commit.

## Langues

L'interface est écrite en anglais américain dans le code : chaque texte passe
par `_("…")` (ou `N_("…")` dans une table), de `src/app/meshcore_i18n.h`. Un
pack de langue, `lang/<code>.lang`, contient un en-tête (`@code`, `@name`,
`@decimal`, `@date`, `@version`) et des paires `msgid "anglais"` /
`msgstr "traduction"` ; les conversions printf (`%s`, `%u`…) doivent rester
les mêmes, dans le même ordre.

`python3 tools/i18n/check.py` liste les textes du code absents de chaque
pack. Quand une version ajoute des textes, relève
`MESHCORE_CORE5_TEXTS_VERSION` dans `src/app/meshcore_version.h` : les packs
plus anciens sont alors signalés dans les Options.

## Polices

Les polices se choisissent à un seul endroit, `src/ui/meshcore_typography.c`.
Les ressources C de `src/ui/fonts/` sont générées par
`tools/fonts/generate.py`, jamais modifiées à la main ; sources et licences
dans [assets/fonts/README.md](../../assets/fonts/README.md).

## Contribuer

- Travailler sur une branche issue de `dev/core5` ; `main` n'est jamais
  modifiée directement.
- Un changement à la fois, avec ses tests, sans nouvel avertissement, les
  tests verts dans les deux constructions.
- Noter ce qu'une version change dans [CHANGELOG.fr.md](../../CHANGELOG.fr.md)
  et [CHANGELOG.md](../../CHANGELOG.md), et tenir à jour le
  [guide d'utilisation](guide-utilisateur.md).
- Tout reste compatible avec le protocole compagnon MeshCore.
- Aucune clé, aucun mot de passe ni aucune position dans les journaux, même
  en partie.
