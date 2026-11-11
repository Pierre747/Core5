# MeshCore T5

[Français](#français) · [English](#english)

## Français

**MeshCore T5 est un prototype d’interface graphique autonome pour un futur
terminal MeshCore sur M5Stack Tab5.** Le développement actuel porte sur un
simulateur natif en C, avec LVGL et SDL2, validé sous CachyOS Linux.

Le matériel cible est le M5Stack Tab5 avec un module radio M5Stack Unit C6L
compatible MeshCore. **Le projet n’est pas encore un firmware MeshCore
fonctionnel sur Tab5 : aucune communication radio n’est implémentée.**

### Disponible aujourd’hui

- Résolution logique paysage **1280 × 720** ; fenêtres aux zooms **1, 0,75 et 0,5**.
- Cinq onglets fonctionnels : **Accueil, Messages, Contacts, Réseau, Réglages**.
- Repères numérotés, sélection violette et pages de réservation.
- Fond `#0B0B10`, violet `#A855F7`, esthétique minimaliste archéofuturiste.
- **Oxanium SemiBold** pour les titres ; **Rajdhani Regular/Medium** pour les textes et menus.
- Polices C statiques, sous-ensemble français **UTF-8 NFC**, 156 glyphes par ressource.
- Architecture modulaire dans `src/ui/`, tests de navigation, de typographie et de rendu SDL.
- Lancement et débogage **F5** dans VS Code ; validation visuelle réalisée pendant le développement.

Le projet est à un stade précoce. Les autres pages affichent des marqueurs,
sans fonctions de messagerie, de contacts ou de réglages réels. Les prochaines
étapes envisagées sont la conception détaillée des pages, l’intégration du
matériel Tab5 et du transport radio, puis les fonctions MeshCore. Elles ne sont
pas des fonctionnalités déjà livrées. Aucune capture d’écran n’est ajoutée à ce stade.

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
Le support Windows/macOS hérité du port amont n’est pas validé pour cette version.

### Documentation, qualité et licences

- [Sources, licences et reproduction des polices](assets/fonts/README.md).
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
no radio communication has been implemented.**

### Available today

- **1280 × 720** logical landscape resolution; window zoom factors **1, 0.75 and 0.5**.
- Five working tabs: **Accueil, Messages, Contacts, Réseau, Réglages**.
- Numbered markers, purple selection and placeholder pages.
- `#0B0B10` background, `#A855F7` accent and a minimal archaeofuturist style.
- **Oxanium SemiBold** headings; **Rajdhani Regular/Medium** text and menus.
- Static C bitmap fonts with a French **UTF-8 NFC** subset, 156 glyphs per resource.
- Modular `src/ui/` architecture, navigation, typography and SDL rendering tests.
- VS Code **F5** launch/debug configuration; visual validation performed during development.

This is an early prototype. Placeholder pages do not provide real messaging,
contact management or settings. Planned work includes detailed page design,
Tab5 hardware and radio transport integration, followed by MeshCore features.
These are future goals, not delivered capabilities. Screenshots are deferred.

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
Inherited Windows/macOS support has not been validated for this version.

### Documentation, quality and licensing

- [Font sources, licenses and regeneration](assets/fonts/README.md) (French).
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
