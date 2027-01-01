# Third-party notices / Composants tiers

The root [LICENSE](LICENSE) applies to original MeshCore T5 contributions. It
does not replace upstream licenses, font licenses or copyright notices.
Le présent inventaire distingue le code original, le port amont, les polices
et les dépendances. Conserver les notices d’origine avec chaque redistribution.

## Code original et port du simulateur

- **MeshCore T5** : MIT, copyright 2026 MeshCore T5 contributors. Cette attribution
  collective n’invente ni personne ni société ; elle a été validée pour la publication.
- **Port PC/VS Code LVGL** : projet dérivé de
  [lvgl/lv_port_pc_vscode](https://github.com/lvgl/lv_port_pc_vscode), base locale
  `c1ea53e`. La notice [licence.txt](licence.txt), copyright 2016 de l’auteur
  amont, est conservée intégralement. Elle couvre les parties héritées, notamment
  le point d’entrée, le HAL, les exemples FreeRTOS et le curseur. Ne pas attribuer
  ces parties exclusivement au nouveau projet. Les modifications originales
  s’ajoutent à cette provenance sous MIT.
- `manifest.json` conserve les métadonnées du générateur de projets du port
  amont. Ce n’est pas une déclaration de propriété du projet MeshCore T5, ni une
  adresse de clonage du futur dépôt. Il n’est pas utilisé par CMake ou F5.

## Sous-modules conservés, sans copie supplémentaire

| Composant | Révision enregistrée | Licence principale | Notice à conserver |
| --- | --- | --- | --- |
| LVGL 10.0.0-dev | `9373f7cd196b365c23b5370240d3db02251e1203` | MIT, avec composants intégrés sous d’autres licences | [lvgl/LICENCE.txt](lvgl/LICENCE.txt) et notices propres ci-dessous |
| FreeRTOS-Kernel, optionnel et désactivé dans le simulateur courant | `7d6890e6501a014e06d5b1fb97c994a71299c6f5` | MIT pour le noyau ; ports tiers à examiner individuellement | [FreeRTOS/LICENSE.md](FreeRTOS/LICENSE.md), en-têtes et licences des ports |

Ces chemins sont des liens Git de sous-modules, pas des sources dupliquées dans
l’historique principal. Un futur clone doit récupérer les sous-modules. Une
archive GitHub du dépôt principal peut ne pas inclure leur contenu ; ne pas
présenter une telle archive comme un paquet autonome complet.

### Bibliothèques et ressources incluses dans LVGL

L’inventaire ci-dessous est fondé sur les fichiers de la révision locale figée.
Il ne faut pas appliquer globalement MIT à tout le répertoire `lvgl/`.

| Élément | Licence / notice | État de la configuration courante |
| --- | --- | --- |
| ThorVG interne | [MIT](lvgl/src/libs/thorvg/LICENSE.txt) | Activé |
| RapidJSON embarqué dans ThorVG | Mentions MIT dans les en-têtes, dont [rapidjson.h](lvgl/src/libs/thorvg/rapidjson/rapidjson.h) ; conserver les mentions propres des fichiers | Source fournie avec ThorVG |
| LodePNG | [zlib](lvgl/src/libs/lodepng/LICENSE.txt) | Activé |
| tiny_ttf / stb | [Double option MIT ou domaine public](lvgl/src/libs/tiny_ttf/LICENSE.txt) ; retenir la notice MIT lors d’une redistribution | Activé, non nécessaire à nos polices statiques |
| QR Code de Nayuki | [MIT](lvgl/src/libs/qrcode/LICENSE.txt) | Activé dans LVGL ; pas une fonction de l’interface actuelle |
| Barcode | [BSD à deux clauses](lvgl/src/libs/barcode/LICENSE.txt) | Activé dans LVGL |
| TJpgDec | [Licence permissive de ChaN](lvgl/src/libs/tjpgd/LICENSE.txt), conserver le copyright | Activé |
| Allocateur TLSF | [Notice BSD](lvgl/src/stdlib/builtin/LICENSE_TLSF.txt) ; termes complets dans [lv_tlsf.h](lvgl/src/stdlib/builtin/lv_tlsf.h) | Utilisé dans la construction native normale |
| printf embarqué | [MIT](lvgl/src/stdlib/builtin/LICENSE_SPRINTF.txt) | Implémentation embarquée sélectionnée |
| LZ4 | [BSD à deux clauses](lvgl/src/libs/lz4/LICENSE.txt) | `LV_USE_LZ4=0` ; code présent dans le sous-module |
| GIF | [Apache-2.0](lvgl/src/libs/gif/LICENSE) | Désactivé |
| NanoVG | [zlib](lvgl/src/libs/nanovg/LICENSE.txt) | Désactivé |
| FrogFS | [MPL-2.0](lvgl/src/libs/frogfs/LICENSE.txt) | Non utilisé par l’interface native |
| FT800/FT813 | [MIT](lvgl/src/libs/FT800-FT813/LICENSE) | Pilote matériel non utilisé |
| VG Lite | [Notice permissive de Vivante](lvgl/src/libs/vg_lite_driver/LICENSE.txt) | Pilote matériel non utilisé |
| FreeType optionnel | [Notice FreeType](lvgl/src/libs/freetype/freetype-LICENSE.txt) | Désactivé ; aucune bibliothèque FreeType système ajoutée |

Les polices intégrées et exemples LVGL ont aussi leurs notices dans
`lvgl/scripts/generators/built_in_font/font_license/` : notamment Montserrat et
les autres polices OFL, Font Awesome (licences distinctes pour fontes, icônes et
code), DejaVu/Bitstream et les autres notices spécifiques. Le thème LVGL et les
exemples restent disponibles ; ne pas supprimer leurs licences lors d’une
redistribution du sous-module. Les ports tiers FreeRTOS ont également des licences
propres dans `FreeRTOS/portable/ThirdParty/` ; ce dossier n’a pas une licence unique.

Les options FFmpeg, libpng, libjpeg-turbo, FreeType et le moteur SDL additionnel
ne sont pas activées dans la construction vérifiée. Les activer exige de revoir
les dépendances et obligations correspondant à la version réellement distribuée.

## Firmware Tab5 (`firmware/`)

- **Initialisation de la carte M5Stack Tab5** (`firmware/main/tab5_board.c`) :
  adaptée du BSP `espressif/m5stack_tab5` d’Espressif
  ([esp-bsp](https://github.com/espressif/esp-bsp/tree/master/bsp/m5stack_tab5),
  fichiers `bsp_display.c`, `bsp_feature_en.c`, `bsp_i2c.c`, `bsp_storage.c`),
  Apache-2.0, copyright Espressif Systems (Shanghai) CO LTD. Les séquences
  d’initialisation des trois écrans (`firmware/main/tab5_init_*.h`) en sont
  copiées sans changement, avec leur en-tête SPDX d’origine.
- **Commande du 5 V du M5-Bus** (extenseur 0x43, broche P2) : relevée dans
  [M5Tab5-UserDemo](https://github.com/m5stack/M5Tab5-UserDemo) de M5Stack
  (`bsp_set_ext_5v_en`), dont le fichier porte l’en-tête Apache-2.0
  d’Espressif. Seule la broche est reprise, pas le code.
- **Pilotes téléchargés à la compilation** par le gestionnaire de composants
  d’ESP-IDF, non copiés dans le dépôt (`firmware/main/idf_component.yml`) :
  `esp_lcd_ili9881c`, `esp_lcd_st7123`, `esp_lcd_touch_gt911`,
  `esp_lcd_touch_st7123`, `esp_io_expander_pi4ioe5v6408` et leurs dépendances
  (`esp_lcd_touch`, `esp_io_expander`, `cmake_utilities`), Apache-2.0,
  Espressif.
- **Caméra avant (SC202CS, MIPI-CSI)** (`firmware/main/tab5_camera.c`) :
  composants Espressif téléchargés à la compilation, non copiés dans le dépôt :
  `esp_video` 2.6.0, `esp_cam_sensor` 2.7.0, `esp_ipa` 2.5.0,
  `esp_sccb_intf` 1.1.0, Apache-2.0, Espressif. Le composant
  `firmware/components/esp_hal_cam` est une cale vide (une ligne CMake) qui
  remplace le nom attendu par `esp_cam_sensor` sous ESP-IDF 5.5. La broche de
  reset de la caméra (extenseur 0x43, P6) et l'horloge 24 MHz sur GPIO36 sont
  relevées dans le BSP `m5stack_tab5` et M5Tab5-UserDemo ; seules les broches
  sont reprises. `firmware/camera/sc202cs_core5.json` est le réglage IPA
  SC202CS d'`esp_cam_sensor` (`sensors/sc202cs/cfg/sc202cs_default.json`,
  Apache-2.0, Espressif) avec une matrice de couleur neutre, pour les P4
  d'avant la révision 3.
- **Préréglages radio MeshCore** (`src/app/meshcore_radio_presets.c`) :
  valeurs publiées par l'API de l'application MeshCore
  (<https://api.meshcore.nz/api/v1/config>), recopiées comme données.
- **ESP-IDF** lui-même : Apache-2.0, avec composants sous d’autres licences ;
  il n’est pas inclus dans le dépôt.

## SDL et bibliothèques système

SDL2 est une dépendance de construction/exécution, sans copie de sa bibliothèque
dans ce dépôt. SDL 2 et versions suivantes sont sous
[licence zlib](https://www.libsdl.org/license.php). Sur le système de vérification,
l’API SDL2 est fournie par **sdl2-compat 2.32.74**, au-dessus de SDL3 ; ces deux
composants conservent leurs notices zlib. Les bibliothèques système C, C++, math
et pthread sont fournies par le système. Aucun de ces binaires n’est proposé à
la publication ici. Avant de distribuer un exécutable ou paquet autonome, inventorier
les bibliothèques effectivement liées et fournir les notices requises, y compris
celles du runtime du compilateur et de la bibliothèque C.

## Polices originales et ressources C générées

| Famille | Copyright | Licence conservée |
| --- | --- | --- |
| Oxanium SemiBold | 2019 The Oxanium Project Authors | [SIL OFL 1.1](assets/fonts/oxanium/OFL.txt) |
| Rajdhani Regular / Medium | 2014 Indian Type Foundry | [SIL OFL 1.1](assets/fonts/rajdhani/OFL.txt) |

Les trois TTF sont des sources nécessaires à la reproduction, pas des binaires
de compilation inutiles. Les cinq C dans `src/ui/fonts/` sont des ressources
de polices dérivées et **restent sous OFL**, avec leurs mentions de provenance.
La licence MIT du programme ne les relicencie pas. Les ressources dérivées sont
nommées `meshcore_display`, `meshcore_text` et `meshcore_menu` ; les noms internes
des TTF originaux n’ont pas été modifiés.

Pour redistribuer : conserver copyright et texte OFL, y compris avec les sous-ensembles
et formats convertis ; respecter tout nom réservé déclaré et ne pas présenter
une version modifiée comme un original ; ne pas vendre la police seule. La
distribution aux côtés d’un programme MIT est permise sans placer le programme
sous OFL. Voir la [FAQ officielle OFL](https://openfontlicense.org/ofl-faq/) et le
[guide des sources et de la génération](assets/fonts/README.md). Une future
distribution binaire devra inclure les notices des polices dans ses documents.

## Outils de génération et de développement

- **lv_font_conv 1.5.3** : [MIT](tools/fonts/LV_FONT_CONV_LICENSE.txt), notice
  conservée pour le convertisseur et le squelette de C produit. Les données
  des glyphes conservent séparément OFL. Le convertisseur n’est pas lié à l’application.
- `tools/fonts/package-lock.json` fige les dépendances npm : notamment argparse
  (Python-2.0), bit-buffer, debug, make-error, mkdirp, opentype.js, pngjs et
  tiny-inflate (MIT). La copie installée, ses dépendances et son moteur de
  conversion sont réinstallables et **exclus** via `node_modules/`. Ne pas les
  redistribuer comme un nouvel outil autonome sans examiner toutes leurs notices.
- CMake, compilateurs, GDB, Python, Node.js/npm et extensions VS Code sont des
  outils externes, pas des dépendances vendoriées. Les fichiers de verrouillage,
  scripts de génération et licences nécessaires restent inclus.

## Portée de la vérification

Les notices citées ont été examinées pour préparer une publication **des sources**.
Aucun fichier tiers n’est modifié et aucune dépendance téléchargée réinstallable
n’est ajoutée au contenu public prévu. Cette liste n’est pas une déclaration que
chaque port matériel, exemple ou dépendance optionnelle est sous MIT. Préserver
l’arborescence et ses en-têtes ; réexaminer les obligations à chaque ajout de
dépendance, activation d’option ou préparation d’un paquet binaire.

## Vector Dots V3 font additions

- D-DIN Bold, Copyright (C) 2017 Datto Inc., SIL Open Font License 1.1.
  Source: <https://github.com/amcchord/datto-d-din>, revision
  `e199c8441e758d6e492cd01ef52c3c67ba4bae26`.
  TTF, OFL, FONTLOG and source record: `assets/fonts/d-din/`.
- Liberation Mono Regular and Liberation Sans Bold 2.1.5,
  Copyright (c) 2010 Google Corporation; Copyright (c) 2012 Red Hat, Inc.,
  SIL Open Font License 1.1. Source: <https://github.com/liberationfonts/liberation-fonts>.
  TTF and complete license: `assets/fonts/liberation/`.
  U+2212 in the generated D-DIN resources also comes from Liberation Sans Bold.
- Noto Sans CJK SC Regular 2.004 (1.0.7, the Chinese interface),
  Copyright 2014-2021 Adobe, with Reserved Font Name 'Source'; Noto is a trademark of Google Inc.
  SIL Open Font License 1.1. Source: <https://github.com/notofonts/noto-cjk>.
  Subset (the characters of `lang/zh.lang`), licence and source record: `assets/fonts/noto-cjk/`;
  generated resource `src/ui/fonts/meshcore_cjk.c` (`tools/fonts/cjk.py`).
  1.0.9: the full set of common characters (GB 2312 level 1), drawn from the same font into
  `fonts/zh-common.font` (`tools/fonts/cjk_common.py`), downloaded by CORE5 on request.
- Source Sans 3 SemiBold (1.0.9, the superscript digits ⁰ ⁴..⁹ only), Copyright 2010-2020 Adobe,
  with Reserved Font Name 'Source', SIL Open Font License 1.1.
  Source: <https://github.com/adobe-fonts/source-sans>. Subset, licence and source record:
  `assets/fonts/source-sans-3/`; glyphs in `src/ui/fonts/meshcore_supplement.c` (`tools/fonts/supplement.py`).

Generated resources have distinct MeshCore names and retain their font copyrights.
See `assets/fonts/README.md` for browser font inspection and substitution details.

## Emoji and QR code additions (0.6.0)

- **Noto Color Emoji** 2.047 (since 0.9.53), Copyright 2013 Google Inc., SIL
  Open Font License 1.1. Source: <https://github.com/googlefonts/noto-emoji>
  (`fonts/NotoColorEmoji.ttf`, also Debian's `fonts-noto-color-emoji`).
  `tools/emoji/generate.py` takes its colour bitmaps (about 1,400 emoji and
  259 flags), resizes them to 36 and 24 px, reduces them to 64 colours and
  packs them in `src/ui/emoji/meshcore_emoji_data.c` (generated); the licence
  is in `assets/emoji/LICENSE-NOTO.txt`. The 172 PNGs used before (Noto Emoji
  2D colour PNG, 72 px, Apache License 2.0, revision
  `99701e07d3d1fe1bdbcdb14964547f0fd592966f`) stay in `assets/emoji/png72/`.
- **quirc** 1.2, Copyright (C) 2010-2012 Daniel Beer, ISC licence.
  Source: <https://github.com/dlbeer/quirc>, through the `espressif/quirc`
  1.2.0~1 component. Library files are copied unchanged into
  `third_party/quirc/` with `LICENSE` and `README.CORE5`.
