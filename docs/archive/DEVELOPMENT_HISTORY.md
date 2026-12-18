# Historique de développement et documentation du port amont

Ce document conserve le README antérieur à la préparation de la publication.
Les états de validation sont historiques ; la validation visuelle des polices
et de la navigation avec F5 a depuis été confirmée par le porteur du projet.
Les commandes de ce document partent de la racine du dépôt. Les instructions
du port amont (autres systèmes, FreeRTOS, options) ne sont pas toutes validées
pour MeshCore T5 ; consulter le [README actuel](../../README.md).

# MeshCore T5 — simulateur LVGL

L’interface MeshCore T5 remplace la démonstration dans le point d’entrée
natif `src/main.c`. Elle utilise LVGL **10.0.0-dev** et un fond `#0B0B10`.
Le module `src/ui/meshcore_navigation.c` crée cinq onglets : **Accueil, Messages,
Contacts, Réseau et Réglages**. La barre inférieure affiche les repères **01 à 05** ;
l’onglet actif se distingue par son texte et son trait violets sur fond teinté.
Cliquer sur un bouton affiche sa page ; le glissement entre les pages est aussi
pris en charge par le composant natif `lv_tabview`.

L’accueil réutilise `src/ui/meshcore_home.c`, avec son titre MeshCore T5 centré,
sa couleur `#A855F7` et son accent géométrique. Les quatre autres pages affichent
uniquement leur numéro, leur nom et « Espace réservé ». Aucune fonction radio
ou métier n’est implémentée. Les boutons partagent la largeur disponible,
y compris à 320 × 480 ; leur hauteur reste adaptée au toucher.

Tous les objets et callbacks de navigation sont gérés par LVGL : détruire
le parent détruit aussi l’interface. Aucun pointeur d’objet global ni donnée
de callback propre à l’application n’est conservé. La table de textes est
constante et les marqueurs utilisent des chaînes à durée de vie statique.

La typographie est centralisée dans `src/ui/meshcore_typography.c` : **Oxanium
SemiBold** (32/24 px) pour les titres et sections, **Rajdhani Regular** (24 px)
pour les textes et **Rajdhani Medium** (22 px, ou 14 px en navigation compacte)
pour les menus. Les cinq ressources C statiques couvrent les accents français,
œ/Œ et æ/Æ, l’apostrophe typographique et la ponctuation usuelle, en UTF-8 NFC.
Elles représentent environ **72,1 Kio** de tables natives ; aucun chargement de
police système n’est nécessaire. Sources officielles, licences OFL, couverture,
mesures et reproduction : [guide des polices](../../assets/fonts/README.md).

### Compiler, tester et lancer avec F5

```bash
cmake -S . -B build
cmake --build build -j 4
ctest --test-dir build --output-on-failure
```

Ouvrir `simulator.code-workspace` dans VS Code, sélectionner
**Debug LVGL demo with gdb**, puis appuyer sur **F5**. La tâche Build
reconstruit `bin/main`. La configuration de débogage est conservée. Le simulateur
natif utilise désormais une résolution logique **1280 × 720 paysage** et une
fenêtre de même taille par défaut. La fenêtre est non redimensionnable afin de
conserver la résolution logique ; l’interface remplit son parent et reste centrée.
Le point d’entrée FreeRTOS optionnel conserve son écran d’origine.

Sur un petit écran, configurer une fenêtre **960 × 540** avec :

```bash
cmake -S . -B build -DMESHCORE_SIMULATOR_ZOOM=0.75
cmake --build build -j 4
```

Les valeurs acceptées sont `1.0` (1280 × 720), `0.75` (960 × 540) et `0.5`
(640 × 360). Pour revenir à la taille native, reconfigurer avec
`-DMESHCORE_SIMULATOR_ZOOM=1.0`. F5 utilise ce choix mémorisé dans CMake sans
modification du workspace. `lv_sdl_window_set_zoom()` adapte la fenêtre et les
coordonnées souris, en conservant **1280 × 720 pixels logiques**. Le tampon
principal RGB565 actuel représente environ 1,76 Mio, quel que soit le zoom ; le pilote
SDL l’alloue hors du pool LVGL, sans augmenter le pool du firmware.

Le test CTest fonctionne sans fenêtre SDL. Il contrôle le titre, les couleurs,
les dimensions, le centrage et l’absence de débordement du titre aux deux
résolutions, 100 créations/destructions par résolution, la destruction par le
parent et le rejet d’un parent NULL. Il vérifie aussi `lv_mem_test()`, la résolution
logique explicite et les limites de l’accent. La compatibilité 320 × 480 est conservée.
Un second test `simulator_sdl` initialise le même module que le simulateur,
utilise le pilote SDL `dummy` et le rendu logiciel, produit des images et vérifie
les trois tailles de fenêtre, le zoom et le maintien de la résolution logique
après traitement des événements. Il détruit aussi les ressources LVGL/SDL.

Le test `meshcore_navigation` parcourt les cinq boutons via leurs événements de
clic natifs : aller/retour, clic répété, retour à l’accueil, page affichée et
sélection exclusive. Il vérifie les textes, les limites des boutons et des
marqueurs ainsi que 20 créations/destructions par résolution (1280 × 720 et
320 × 480), puis la destruction par le parent. Le test SDL affiche désormais
la navigation complète et injecte des pressions/relâchements souris aux
coordonnées de chacun des cinq boutons, aux trois zooms, avec rendu de chaque page.

### Vérification mémoire native isolée

```bash
cmake -S . -B build/sanitizers \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DLV_BUILD_CONF_PATH=tests/lv_conf_sanitizers.h \
  '-DCMAKE_C_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' \
  '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' \
  '-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined'
cmake --build build/sanitizers --target test_meshcore_home test_meshcore_navigation test_meshcore_typography test_simulator -j 4
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 \
  ctest --test-dir build/sanitizers --output-on-failure
```

Construire uniquement ces cibles évite d’écraser `bin/main` utilisé par F5.
La configuration de test remplace uniquement l’allocateur LVGL par celui de la
bibliothèque C pour qu’ASan/LeakSanitizer distingue les allocations individuelles.
Le pool interne de la configuration normale limite cette visibilité.
Ces tests ne valident ni le rendu visuel sur le bureau, ni le matériel,
ni les messages radio futurs. Ils n’injectent pas de panne d’allocation : certains
chemins internes LVGL peuvent échouer avant le retour du constructeur. Les contrôles
de retour du module ne garantissent donc pas la récupération d’un épuisement global.
Aucune instrumentation n’est imposée au firmware.

Historique mission 2, vérifications exécutées le 11 novembre 2026 : compilation native réussie sans
avertissement dans le journal de compilation ; CTest 1/1 réussi ; ASan/UBSan
1/1 réussi, puis ASan/UBSan avec détection des fuites 1/1 réussi hors sandbox.
Dans la sandbox, LeakSanitizer s’interrompt avec une erreur liée à `ptrace` :
utiliser un terminal local pour la commande complète ci-dessus. Un avertissement
GCC `-Wstringop-overread` apparaît dans le code tiers ThorVG
(`tvgLottieParser.cpp`) lors de la construction instrumentée optimisée ; aucun
avertissement ne provient du module ajouté. Le rendu graphique et F5 n’ont pas
été réexécutés dans cette session.

Les instructions du port LVGL d’origine sont conservées ci-dessous.

Mission 3, vérifications du 11 novembre 2026 : compilation native réussie sans
avertissement ; CTest **2/2 réussi** ; ASan/UBSan **2/2 réussi** puis
ASan/UBSan/LeakSanitizer **2/2 réussi** hors sandbox. L’avertissement ThorVG décrit
plus haut reste présent dans la construction instrumentée. Un zoom CMake invalide
(`0`) a été rejeté comme prévu. `git diff --check` réussit. `bin/main` a aussi
fonctionné deux secondes avec SDL `dummy` jusqu’à l’arrêt volontaire par `timeout`
(code 124), avec uniquement les avertissements LVGL existants sur les contrôles
d’intégrité mémoire et de styles. Le bureau graphique, les interactions souris
réelles et le lancement F5 restent à confirmer manuellement ; ni les tests ni
les sanitizers ne garantissent la récupération après épuisement mémoire dans
les bibliothèques tierces.

Navigation à cinq onglets, vérifications du 11 novembre 2026 : compilation
native et compilation des cibles de test instrumentées réussies sans
avertissement dans leurs journaux incrémentaux. CTest **3/3 réussi** ;
ASan/UBSan **3/3 réussi** ; ASan/UBSan/LeakSanitizer **3/3 réussi** hors sandbox.
`git diff --check` réussit. La résolution, les zooms, les fichiers tiers, le firmware
et le workspace F5 restent inchangés. Le rendu sur le bureau et la touche F5
n’ont pas été réessayés manuellement ; les clics SDL sont automatisés sans fenêtre visible.

Mission 4, vérifications du 11 novembre 2026 : compilation native réussie et
construction des quatre exécutables C instrumentés réussie, sans avertissement
dans les journaux finaux de cette modification. CTest **5/5 réussi** ; suite
ASan/UBSan **5/5 réussie**, puis ASan/UBSan/LeakSanitizer **5/5 réussie** hors
sandbox (le cinquième contrôle est un script Python UTF-8/NFC, non instrumenté).
Les tests couvrent les 156 glyphes des cinq ressources, sans fallback ni carré,
les dix phrases demandées et une phrase de ponctuation, leurs bitmaps et le rendu
dans le tampon SDL aux trois zooms. La navigation et les limites des libellés
restent vérifiées aux deux résolutions. `generate.py --check` confirme la
reproduction identique des cinq C ; `git diff --check` réussit.
Le rendu physique sur Tab5, l’inspection visuelle sur le bureau et F5 restent à
confirmer manuellement. Aucun fichier de bibliothèque tierce, aucune configuration
de résolution/zoom ni le workspace de débogage n’a été modifié pour cette mission.

# VSCode Simulator project for LVGL

[LVGL](https://github.com/lvgl/lvgl) is written mainly for microcontrollers and embedded systems, however you can run the library **on your PC** as well without any embedded hardware. The code written on PC can be simply copied when your are using an embedded system.

This project is pre-configured for VSCode and should work work on Windows, Linux and MacOs as well. FreeRTOS is also included and can be optionally enabled to better simulate embedded system's behavior.

## Get started

### Install SDL and the build tools

- **Windows (vcpkg):** `vcpkg install sdl2`  (`vcpkg` can be installed from [https://github.com/microsoft/vcpkg](https://github.com/microsoft/vcpkg)) Also install either MinGW or another compiler and `cmake`.
- **macOS (Homebrew):** `brew install sdl2 cmake make`
- **Linux:**
  - **Debian/Ubuntu:** `sudo apt install build-essential cmake libsdl2-dev`
  - **Arch:** `sudo pacman -S base-devel cmake sdl2`
  - **Fedora:** `sudo dnf install @development-tools cmake SDL2-devel`
- **Manual Installation of SDL:** Download from [SDL’s website](https://github.com/libsdl-org/SDL/releases) and place headers/libraries in your project.
- **Verify Installation:** `sdl2-config --version`, `cmake --version`, `gcc --version`, `g++ --version` (should return the installed version).

### Get the PC project

Clone the PC project and the related sub modules:

```bash
git clone --recursive https://github.com/lvgl/lv_port_pc_vscode
```

## Usage

### Visual Studio Code

1. Be sure you have installed [SDL and the build tools](#install-sdl-and-the-build-tools)
2. Open the project by double clicking on `simulator.code-workspace` or opening it with `File/Open Workspace from File`
3. Install the recommended plugins
4. Click the Run and Debug page on the left, and select `Debug LVGL demo with gdb` from the drop-down on the top. Like this:
[Illustration historique du port amont](https://github.com/lvgl/lv_port_pc_vscode/assets/7599318/f527b235-5718-4949-b5f0-bd807b3a64ba)
5. Click the Play button or hit F5 to start debugging.

#### ArchLinux User

VSCode does not officially provide an installation package under Arch, you need to use the AUR manager `paru` to install it.
The command is as follows:

```bash
paru -S visual-studio-code-bin
```

#### macOS

Apple's default clang does not support the `-fsanitize=leak` flag.

to build using the latest version of clang from homebrew, do the following:

1. `brew install llvm`

2. cmd+shift+p and run `Cmake: select a kit`, then `[Scan for kits]`

3. then cmd+shift+p and run `Cmake: select a kit`, select the version of clang you just installed from homebrew (it should say `Using compilers C=/opt/homebrew/opt/llvm/bin/clang ...`)

4. reconfigure by running cmd+shift+p `Cmake: Configure`

5. build using [step 4 above](#visual-studio-code)

### FreeRTOS configuration
To correctly configure the project, the RTOS (Real-Time Operating System) requires a significant amount of heap memory, especially when debugging an SDL (Simple DirectMedia Layer) window application. In this project, the heap memory has been experimentally set to **512 MB**.

```c
#define configTOTAL_HEAP_SIZE ( ( size_t ) ( 512 * 1024 * 1024 ) )  // 512 MB Heap
```
This configuration ensures that the SDL window is displayed in a timely manner. If this value is reduced, it may cause significant delays in the SDL window's appearance. If the allocated heap memory is too small, the window may fail to appear altogether.
Therefore, it is crucial to allocate sufficient heap memory to ensure smooth execution and debugging experience.

### Enable FreeRTOS
To enable the rtos part of this project select in lv_conf.h `#define LV_USE_OS   LV_OS_NONE` to `#define LV_USE_OS  LV_OS_FREERTOS`
Additionaly you have to enable the compilation of all FreeRTOS Files by turning on the `option(USE_FREERTOS "Enable FreeRTOS" OFF)` in the CMakeLists.txt file or
by enabling the same flag from the command line when bootstrapping `cmake`:

```bash
cmake -B build -DUSE_FREERTOS=ON
```

### CMake

This project uses CMake under the hood which can be used without Visula Studio Code too. Just type these in a Terminal when you are in the project's root folder:

```bash
mkdir build
cd build
cmake ..
make -j
```

## Run demos and examples

MeshCore T5 runs by default in the native simulator. To restore the original widgets demo (`lv_demo_widgets()`) or run a different demo or example from the LVGL library,
simply replace the demo function call in the code with another one—such as `lv_demo_benchmark()` or `lv_example_label_1()`.

```c
int main(int argc, char **argv)
{
  /* ... */
  /* Run the default demo */
  /* To try a different demo or example, replace this with one of: */
  /* - lv_demo_benchmark(); */
  /* - lv_demo_stress(); */
  /* - lv_example_label_1(); */
  /* - etc. */
  lv_demo_widgets();

  while(1) {
      /* ... */
  }
  return 0;
}
```

## Optional library

There are also FreeType and FFmpeg support. You can install these according to the followings:

### Linux

```bash
# FreeType support
wget https://kumisystems.dl.sourceforge.net/project/freetype/freetype2/2.13.2/freetype-2.13.2.tar.xz
tar -xf freetype-2.13.2.tar.xz
cd freetype-2.13.2
make
make install
```

```bash
# FFmpeg support
git clone https://git.ffmpeg.org/ffmpeg.git ffmpeg
cd ffmpeg
git checkout release/6.0
./configure --disable-all --disable-autodetect --disable-podpages --disable-asm --enable-avcodec --enable-avformat --enable-decoders --enable-encoders --enable-demuxers --enable-parsers --enable-protocol='file' --enable-swscale --enable-zlib
make
sudo make install
```
### (RT)OS support
Works with any OS like pthred, Windows, FreeRTOS, etc. It has build in support for FreeRTOS.

## Test
This project is configured for [VSCode](https://code.visualstudio.com) and is tested on:
- Ubuntu Linux
- Windows WSL (Ubuntu Linux)

It requires a working version of GCC, GDB and make in your path.

To allow debugging inside VSCode you will also require a GDB [extension](https://marketplace.visualstudio.com/items?itemName=webfreak.debug) or other suitable debugger. All the requirements, build and debug settings have been pre-configured in the [.workspace](../../simulator.code-workspace) file.

The project can use **SDL** but it can be easily relaced by any other built-in LVGL dirvers.

## Integration with LVGL Pro

This project supports integration with LVGL Pro projects for UI development.

### Setup

1. Configure CMake with your LVGL Pro project folder:

```bash
cmake -B build -DLVGL_PRO_PROJECT_DIR=<path-to-lvgl-pro-project>
```

Build your project:

```bash
cmake --build build
```

### Usage in Code

In your main.c, include the UI header from your LVGL Pro project and replace the default demo with your screen.

```c
#include "ui.h"

int main(void) {

    /*Initialization code for LVGL*/

    /* Initialize the LVGL Pro UI */
    ui_init("<path-to-lvgl-pro-project>");

    /* ... rest of your application ...*/
}
```
