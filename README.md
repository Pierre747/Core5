# MeshCore T5

[Français](#français) · [English](#english)

## Français

**MeshCore T5 est un prototype d’interface graphique autonome pour un futur
terminal MeshCore sur M5Stack Tab5.** Le développement actuel porte sur un
simulateur natif en C, avec LVGL et SDL2, validé sous CachyOS Linux.

Le matériel cible est le M5Stack Tab5 avec un module radio M5Stack Unit C6L
compatible MeshCore. **Le projet n’est pas encore un firmware MeshCore
fonctionnel sur Tab5 : aucune communication radio n’est implémentée.**
Un firmware « bêta écran » tourne déjà sur la Tab5 avec les données simulées
(écran, tactile, rétroéclairage, microSD, module GPS) :
[docs/FIRMWARE_TAB5.md](docs/FIRMWARE_TAB5.md).

### Disponible aujourd’hui

- Résolution logique paysage **1280 × 720** ; fenêtres aux zooms **1, 0,75 et 0,5**.
- Cinq onglets fonctionnels : **Accueil, Messages, Contacts, Carte, Réglages**.
- Tableau de bord avec **radar holographique violet animé**, cinq nœuds fictifs fixes et indication SIMULATION.
- Détection simulée : points presque invisibles au repos, illumination au passage du rayon, onde circulaire puis extinction progressive.
- Habillage terminal épuré : quatre indicateurs, dots et micro-séparateurs, sans encart technique lourd.
- Balayage suspendu hors de l’Accueil, puis repris sans saut au retour ; aucune mesure radio réelle.
- Page Carte : carte tactique sombre en plein cadre, fonds multiples sur microSD (PNG, JPEG, BIN, `layer.json`), lecture en tâche de fond, repli sur un zoom inférieur, cache temporaire séparé, Options > Système > Carte ; CARTO Dark Matter et Geoapify en ligne (clé personnelle, cache, zones Geoapify), Wi-Fi et accès Internet vérifié ; voir `docs/MAPS.md`.
- **Options** en trois familles : **Affichage et verrouillage** (thème violet ou vision nocturne, son, clavier AZERTY/QWERTY/QWERTZ, langue, horloge 12/24 h et fuseau, rétroéclairage, veille et verrouillage), **Système** (profil Mesh, radio LoRa MeshCore, ajout automatique et suppression des contacts inactifs, Wi-Fi, Bluetooth clavier et souris, GPS et position fixe, carte, sauvegardes et journaux sur microSD) et **Mise à jour** (vérification simulée, Releases GitHub à l’étape 2).
- Repères numérotés et sélection violette dans la navigation inférieure.
- Fond `#0B0B10`, violet `#A855F7`, esthétique minimaliste archéofuturiste.
- **Oxanium SemiBold** pour les titres ; **Rajdhani Regular/Medium** pour les textes et menus.
- Polices C statiques, sous-ensemble français **UTF-8 NFC**, 156 glyphes par ressource.
- Architecture modulaire dans `src/ui/`, tests de navigation, de typographie et de rendu SDL.
- Lancement et débogage **F5** dans VS Code ; validation visuelle réalisée pendant le développement.

Le projet est à un stade précoce. Le radar affiche exclusivement des positions
de démonstration déterministes : aucune connexion réseau, LoRa, UART, USB ou BLE.
Messages et Contacts restent provisoires. La carte, les réglages matériels et
la radio ne sont pas opérationnels. Les prochaines étapes envisagées sont
l’enrichissement des pages, la cartographie hors ligne, l’intégration du matériel
Tab5 et du transport radio, puis les fonctions MeshCore. Aucune capture d’écran
n’est ajoutée au dépôt avant validation visuelle.

### Compiler et lancer le simulateur

Prérequis : compilateurs C/C++, CMake, outil de construction natif et bibliothèque
SDL2 avec ses en-têtes. Python 3 permet d’exécuter le cinquième test UTF-8/NFC.
GDB et les extensions C/C++ / CMake Tools de VS Code sont nécessaires au débogage F5.
Les sous-modules `lvgl/` et `FreeRTOS/` doivent être présents aux versions enregistrées
par Git ; récupérer récursivement les sous-modules lors d’un futur clonage.
Les polices générées sont fournies : npm et les polices du PC ne sont pas requis
pour compiler ou lancer le simulateur.

Depuis la racine de ce dépôt :

```bash
cmake -S . -B build
cmake --build build -j 4
ctest --test-dir build --output-on-failure
```

Dans VS Code, ouvrir `simulator.code-workspace`, sélectionner
**Debug LVGL demo with gdb**, puis appuyer sur **F5**. La tâche Build reconstruit
`bin/main`. Le lancement direct est aussi possible avec `./bin/main` dans une
session graphique.

Pour une fenêtre plus petite, puis relancer F5 :

```bash
cmake -S . -B build -DMESHCORE_SIMULATOR_ZOOM=0.75
cmake --build build -j 4
```

Valeurs acceptées : `1.0` → 1280 × 720, `0.75` → 960 × 540,
`0.5` → 640 × 360. La résolution **logique** reste 1280 × 720 dans tous les cas.

Sans recompiler, deux variables d’environnement changent la fenêtre au lancement :
`MESHCORE_SIMULATOR_ZOOM=0.75 ./bin/main` (ou `0.5`, `1`) et
`MESHCORE_SIMULATOR_SIZE=320x480 ./bin/main` pour la mise en page compacte.

#### Souris, clavier et gestes dans le simulateur

Le simulateur reproduit le toucher de la Tab5 :

- **molette** (ou glissement à deux doigts sur un pavé tactile) : fait défiler la zone
  située sous le pointeur, jamais la navigation de gauche ni la page cachée derrière un
  panneau ; sur la carte, elle zoome autour du pointeur. Maj + molette : défilement horizontal ;
- **clic gauche maintenu et glissé** : fait défiler comme un doigt, y compris en partant
  d’un bouton (qui n’est alors pas déclenché) ;
- **barre de défilement** : se saisit et se fait glisser (bande de 14 px à droite de la zone) ;
- **Échap** : ferme le panneau, le menu ou l’éditeur du dessus ; si du texte saisi serait
  perdu (clé API, mot de passe, nom), une confirmation « Abandonner la saisie ? » s’affiche ;
- **clic en dehors** d’un panneau ou d’un menu : le ferme (même confirmation si besoin) ;
- **changement de page** : ferme tout ce qui était ouvert sur la page quittée ;
- le clavier de l’ordinateur écrit dans le champ ouvert ; **Tab** ne promène plus le focus
  d’une page à l’autre. F2 et F3 gardent leur rôle (accusés perdus, QR de démo).

#### Diagnostic de la carte

`env MESHCORE_MAP_DEBUG=1 ./bin/main` suit chaque étape de la carte dans le terminal (fond,
requêtes, codes HTTP, décodage, cache, tuiles affichées), sans jamais écrire une clé.
`./bin/core5_map_probe carto` (ou `geoapify`) teste une vraie tuile avec ta clé, saisie sans
écho. Détails dans [docs/MAPS.md](docs/MAPS.md).

#### Champs de saisie et presse-papiers

- **Ctrl+V** colle, **Ctrl+C** copie, **Ctrl+X** coupe, **Ctrl+A** sélectionne tout
  (aussi Ctrl+Inser, Maj+Inser, Maj+Suppr) ; flèches, Début et Fin déplacent le curseur,
  avec **Maj** pour sélectionner ; un glissement sur le texte sélectionne aussi. Le
  presse-papiers est celui de l’ordinateur, sous X11 comme sous Wayland (SDL2).
- Taper, coller ou effacer sur une sélection la remplace, au clavier de l’ordinateur
  comme au clavier CORE5.
- Une **icône de collage** apparaît à droite du champ quand le presse-papiers contient du
  texte.
- Champs sensibles (clés CARTO et Geoapify, mot de passe Wi-Fi, clé d’un canal privé,
  mot de passe d’une room) : masqués par défaut, avec un **œil** à droite du champ (barré :
  masqué ; ouvert : en clair) qui bascule sans perdre le texte, le curseur ni la sélection ;
  collage autorisé, **copie et coupe refusées** ; masqués de nouveau à la fermeture du panneau.
- Sur la Tab5 : œil et icône de collage au doigt ; pas de presse-papiers système ni de
  raccourcis Ctrl, mais un presse-papiers en mémoire vive partagé entre les champs.
Le support Windows/macOS hérité du port amont n’est pas validé pour cette version.

### Documentation, qualité et licences

- [Sources, licences et reproduction des polices](assets/fonts/README.md).
- [Architecture, cycle de vie et validation du tableau de bord/radar](docs/UI_ARCHITECTURE.md).
- [Historique de développement et instructions du port amont](docs/DEVELOPMENT_HISTORY.md).
- [Vérifications de publication et sanitizers](docs/PUBLICATION.md).
- [Composants tiers et obligations de redistribution](THIRD_PARTY_NOTICES.md).
- [Règles de contribution au projet](AGENTS.md).

Le code original MeshCore T5 est sous **licence MIT**, voir [LICENSE](LICENSE).
Le copyright 2026 est attribué collectivement à « MeshCore T5 contributors » ;
cette attribution ne désigne pas une organisation juridique.
Le port de simulateur d’origine conserve sa [notice MIT](licence.txt).
LVGL, FreeRTOS, SDL et les autres composants gardent leurs licences propres.
Les TTF **et les ressources C dérivées** d’Oxanium et Rajdhani restent sous
**SIL Open Font License 1.1**, et ne sont pas relicenciés sous MIT.

## English

[Français](#français) · [English](#english)

**MeshCore T5 is a graphical interface prototype for a future standalone
MeshCore terminal on M5Stack Tab5.** Current development focuses on a native
C simulator using LVGL and SDL2, validated on CachyOS Linux.

The target hardware is the M5Stack Tab5 with a MeshCore-compatible M5Stack
Unit C6L radio module. **This is not yet working MeshCore firmware for Tab5:
no radio communication has been implemented.** A "screen beta" firmware
already runs on the Tab5 with the simulated data (screen, touch, backlight,
microSD, GPS module): [docs/FIRMWARE_TAB5.md](docs/FIRMWARE_TAB5.md).

### Available today

- **1280 × 720** logical landscape resolution; window zoom factors **1, 0.75 and 0.5**.
- Five working tabs: **Accueil, Messages, Contacts, Carte, Réglages**.
- Dashboard with an **animated purple holographic radar**, five fixed fictional nodes and a SIMULATION indicator.
- Simulated detection: almost invisible resting nodes, a bright echo on sweep passage, an expanding ring and gradual fading.
- Minimal terminal styling: four status lines, dots and fine separators, without a boxed technical panel.
- Sweep pauses outside Home and resumes without a time jump; it never represents real radio measurements.
- Map page: full-page dark tactical map, several basemaps on microSD (PNG, JPEG, BIN, `layer.json`), background loading, lower-zoom fallback, separate temporary cache, Options > Système > Carte; CARTO Dark Matter and Geoapify online (personal key, cache, Geoapify areas), Wi-Fi and checked Internet access; see `docs/MAPS.md`.
- **Options** in three families: **Affichage et verrouillage** (violet or night-vision theme, sound, AZERTY/QWERTY/QWERTZ keyboard, language, 12/24 h clock and time zone, backlight, sleep and lock), **Système** (Mesh profile, MeshCore LoRa radio, auto-add and removal of inactive contacts, Wi-Fi, Bluetooth keyboard and mouse, GPS and fixed position, map, backups and logs on microSD) and **Mise à jour** (simulated check, GitHub Releases in phase 2).
- Numbered markers and purple selection in the bottom navigation bar.
- `#0B0B10` background, `#A855F7` accent and a minimal archaeofuturist style.
- **Oxanium SemiBold** headings; **Rajdhani Regular/Medium** text and menus.
- Static C bitmap fonts with a French **UTF-8 NFC** subset, 156 glyphs per resource.
- Modular `src/ui/` architecture, navigation, typography and SDL rendering tests.
- VS Code **F5** launch/debug configuration; visual validation performed during development.

This is an early prototype. Radar positions are deterministic demonstration data:
there is no network, LoRa, UART, USB or BLE connection. Messages and Contacts
remain placeholders. Mapping, hardware settings and radio communication are not
operational. Planned work includes richer pages, offline mapping, Tab5 hardware
and radio transport integration, followed by MeshCore features. Repository
screenshots are deferred until visual validation.

### Build and run the simulator

Requirements: C/C++ compilers, CMake, a native build tool and SDL2 development
headers/library. Python 3 enables the fifth UTF-8/NFC test. GDB and the VS Code
C/C++ / CMake Tools extensions are needed for F5 debugging.
The `lvgl/` and `FreeRTOS/` submodules must be present at their recorded Git
revisions; retrieve submodules recursively when cloning the future repository.
Generated fonts are included: neither npm nor system fonts are needed to build
or run the simulator.

From the repository root:

```bash
cmake -S . -B build
cmake --build build -j 4
ctest --test-dir build --output-on-failure
```

Open `simulator.code-workspace` in VS Code, select **Debug LVGL demo with gdb**,
then press **F5**. The Build task rebuilds `bin/main`. You can also run
`./bin/main` directly from a graphical desktop session.

For a smaller window, rebuild and restart F5:

```bash
cmake -S . -B build -DMESHCORE_SIMULATOR_ZOOM=0.75
cmake --build build -j 4
```

Accepted values: `1.0` → 1280 × 720, `0.75` → 960 × 540,
`0.5` → 640 × 360. The **logical** resolution remains 1280 × 720.

Without rebuilding, two environment variables change the window at launch:
`MESHCORE_SIMULATOR_ZOOM=0.75 ./bin/main` (or `0.5`, `1`) and
`MESHCORE_SIMULATOR_SIZE=320x480 ./bin/main` for the compact layout.

#### Mouse, keyboard and gestures in the simulator

The simulator mimics the Tab5 touch screen:

- **wheel** (or a two-finger touchpad swipe): scrolls the area under the pointer, never
  the left navigation nor the page hidden behind a sheet; over the map it zooms around the
  pointer. Shift + wheel scrolls sideways;
- **left-button drag**: scrolls like a finger, even when starting on a button (which is
  then not triggered);
- **scrollbar**: can be grabbed and dragged (14 px band on the right of the area);
- **Escape**: closes the topmost sheet, menu or editor; when typed text would be lost
  (API key, password, name), an “Abandonner la saisie ?” confirmation appears first;
- **click outside** a sheet or menu closes it (same confirmation when needed);
- **page change**: closes whatever was open on the page left;
- the computer keyboard types into the open field; **Tab** no longer walks the focus from
  page to page. F2 and F3 keep their roles (lost acknowledgements, demo QR).

#### Map diagnostics

`env MESHCORE_MAP_DEBUG=1 ./bin/main` traces every map step in the terminal (basemap,
requests, HTTP status, decoding, cache, tiles drawn), never a key. `./bin/core5_map_probe carto`
(or `geoapify`) tests one real tile with your key, typed without echo. See
[docs/MAPS.md](docs/MAPS.md).

#### Text fields and clipboard

- **Ctrl+V** pastes, **Ctrl+C** copies, **Ctrl+X** cuts, **Ctrl+A** selects all (also
  Ctrl+Insert, Shift+Insert, Shift+Delete); arrows, Home and End move the cursor, with
  **Shift** to select; dragging over the text selects too. The clipboard is the
  computer’s, on X11 and Wayland alike (SDL2).
- Typing, pasting or erasing over a selection replaces it, with the computer keyboard
  or the CORE5 keyboard.
- A **paste icon** shows on the right of the field while the clipboard holds text.
- Sensitive fields (CARTO and Geoapify keys, Wi-Fi password, private channel key, room
  password): masked by default, with an **eye** on the right of the field (crossed: masked;
  open: shown in clear) that switches without losing text, cursor or selection; paste
  allowed, **copy and cut refused**; masked again when the panel closes.
- On the Tab5: eye and paste icon by touch; no system clipboard nor Ctrl shortcuts, but a
  RAM clipboard shared by the fields.
Inherited Windows/macOS support has not been validated for this version.

### Documentation, quality and licensing

- [Font sources, licenses and regeneration](assets/fonts/README.md) (French).
- [Dashboard/radar architecture, lifetime and validation](docs/UI_ARCHITECTURE.md) (French).
- [Development history and upstream port instructions](docs/DEVELOPMENT_HISTORY.md).
- [Publication checks and sanitizers](docs/PUBLICATION.md) (French).
- [Third-party components and redistribution obligations](THIRD_PARTY_NOTICES.md).
- [Project contribution rules](AGENTS.md) (French).

Original MeshCore T5 code is **MIT licensed**; see [LICENSE](LICENSE).
Copyright 2026 is collectively attributed to “MeshCore T5 contributors”; this
does not claim that a legal organization exists.
The original simulator port retains its [MIT notice](licence.txt).
LVGL, FreeRTOS, SDL and other third-party components retain their own licenses.
Both the original Oxanium/Rajdhani **TTFs and generated C font resources** remain
under the **SIL Open Font License 1.1** and are not relicensed under MIT.
