# Typographie MeshCore T5

Les TTF de ce dossier sont conservés pour reproduire les ressources. Ils ne sont
pas ouverts au lancement et ne sont pas liés à l’exécutable. Le rendu utilise
exclusivement les tableaux C de `src/ui/fonts/`. Le module
`src/ui/meshcore_typography.c` centralise les références ; les composants demandent
une police par rôle, sans connaître les symboles des ressources.

## Origine et licences

- **Oxanium SemiBold**, graisse 600 : dépôt de l’auteur Severin Meyer,
  [sevmeyer/oxanium](https://github.com/sevmeyer/oxanium/tree/a8f39e0c71186190027a093e9001459410192d1e),
  fichier `fonts/ttf/Oxanium-SemiBold.ttf`. Copyright 2019 The Oxanium Project Authors.
- **Rajdhani Regular**, graisse 400, et **Medium**, graisse 500 : distribution
  officielle [Google Fonts](https://github.com/google/fonts/tree/8772f86137e17678cbd3584ca9a3c9486c3e7e50/ofl/rajdhani),
  fichiers `Rajdhani-Regular.ttf` et `Rajdhani-Medium.ttf`. Copyright (c) 2014,
  Indian Type Foundry. Projet amont : [itfoundry/rajdhani](https://github.com/itfoundry/rajdhani).

Versions figées par les commits ci-dessus et SHA-256 dans
`tools/fonts/generate.py`. Les noms et graisses ont également été inspectés
dans les tables TTF avec FontTools 4.68.0 lors de l’intégration.

- **Noto Sans CJK SC Regular** 2.004 (1.0.7, l’interface en chinois) : paquet
  `fonts-noto-cjk` (`NotoSansCJK-Regular.ttc`, face 2), réduit par
  `tools/fonts/cjk.py --subset` aux seuls caractères de `lang/zh.lang` et à la
  ponctuation chinoise : `noto-cjk/NotoSansSC-CORE5.otf` (130 Ko). Copyright
  2014-2021 Adobe, nom réservé « Source ». Rendu en 13 et 20 px dans
  `src/ui/fonts/meshcore_cjk.c`, chaîné en dernier recours après chaque police.

Les deux familles sont sous **SIL Open Font License 1.1**. Les fichiers `OFL.txt`
complets et les copyrights sont conservés dans les sous-dossiers respectifs.
Distribuer ces licences avec les ressources dérivées, y compris dans un futur
produit embarqué. Les ressources dérivées sont nommées `meshcore_display`,
`meshcore_text` et `meshcore_menu`, sans modifier les TTF d’origine. Chaque C
généré porte une mention de copyright, de licence et de provenance.
Le convertisseur LVGL est sous MIT ; sa notice est conservée dans
`tools/fonts/LV_FONT_CONV_LICENSE.txt`.

## Rôles, tailles et empreinte

| Rôle | Source | Taille | Tables natives estimées |
| --- | --- | --- | ---: |
| Titre MeshCore T5 | Oxanium SemiBold | 32 px | 28 011 octets |
| Titres des sections | Oxanium SemiBold | 24 px | 17 707 octets |
| Texte courant, « Espace réservé » | Rajdhani Regular | 24 px | 11 914 octets |
| Libellés de navigation | Rajdhani Medium | 22 px | 10 538 octets |
| Navigation compacte à 320 × 480 | Rajdhani Medium | 14 px | 5 610 octets |

La navigation compacte s’applique en dessous de 640 pixels **logiques** de large.
Le zoom SDL n’altère pas ce choix : à 1280 × 720, les libellés restent en 22 px,
même lorsque la fenêtre mesure 640 × 360. Les autres tailles ne changent pas.
Les polices titre, section et texte utilisent respectivement des hauteurs de ligne
de 37, 29 et 24 pixels (métriques issues de la conversion).

Total mesuré : **73 780 octets, soit environ 72,1 Kio**, somme des sections
`.rodata` et `.data.rel.ro*` des cinq objets natifs compilés, sans instrumentation.
Les objets n’ont ni `.bss` ni données modifiables ordinaires. Les pointeurs des
descripteurs sont relocalisés sur la cible native ; leur placement en flash sur
Tab5 devra être confirmé par l’édition de liens du firmware. Les alignements,
pointeurs 32/64 bits et options du compilateur peuvent changer le total.
Cette mesure ne représente pas la mémoire des objets LVGL, des tampons graphiques
ou du rendu logiciel. Les trois TTF sources totalisent 791 100 octets sur disque
et ne sont pas embarqués dans le programme.

Commande de mesure depuis la racine :

```bash
size -A build/CMakeFiles/meshcore_ui.dir/src/ui/fonts/*.o
```

## Couverture du français

Chaque ressource comprend **156 glyphes** : ASCII imprimable U+0020–U+007E,
plus les 61 caractères de `tools/fonts/charset.txt` :

```text
 §«°±·»ÀÁÂÄÆÇÈÉÊËÍÎÏÓÔÖÙÚÛÜàáâäæçèéêëíîïóôöùúûüÿŒœŸ–—‘’“”•…€−
```

Cela couvre les accents français précomposés, les majuscules accentuées, ç/Ç,
œ/Œ, æ/Æ, l’espace insécable U+00A0, l’apostrophe typographique, les guillemets,
tirets, points de suspension, degrés et euro. Les textes du projet sont en
**UTF-8 NFC** et `LV_TXT_ENC` est déjà configuré en UTF-8 dans `lv_conf.h`.
Aucune normalisation automatique n’est ajoutée aux entrées externes : celles-ci
devront être validées/normalisées lors d’une future intégration radio.
Les séquences NFD, les emoji, les autres alphabets et l’espace fine insécable
U+202F ne font pas partie du sous-ensemble. Pour les textes actuels, utiliser
U+00A0 comme espace insécable ; toute extension doit mettre à jour les ressources
et les tests. Les polices ne déclarent pas de fallback qui masquerait un glyphe manquant.

## Reproduction hors compilation normale

Prérequis uniquement pour régénérer : Python 3 (bibliothèque standard), Node.js
et une version de npm compatible avec Node.js. Aucun FontTools ni FreeType système
n’est nécessaire. Le convertisseur embarque son moteur de rastérisation.

Depuis la racine :

```bash
npm --prefix tools/fonts ci --ignore-scripts --no-audit --no-fund
python3 tools/fonts/generate.py
python3 tools/fonts/generate.py --check
```

`package-lock.json` fixe **lv_font_conv 1.5.3** et son contenu distribué.
L’installation npm nécessite le réseau ; ensuite la génération est hors ligne.
Le script vérifie les SHA-256 des TTF et licences ainsi que la normalisation NFC,
puis génère des C statiques avec `--format lvgl --bpp 4 --no-compress
--no-prefilter`, le sous-ensemble ASCII et les caractères supplémentaires.
Le crénage est conservé. Les sorties sont déterministes ; `--check` les régénère
temporairement et compare leur contenu sans modifier le projet.

L’installation exécutée ici a émis un avertissement de compatibilité entre
Node.js 20.20.2 et npm 12.2.2. L’installation du convertisseur, la génération et
la comparaison des sorties ont néanmoins abouti. Utiliser un couple Node/npm
compatible pour les régénérations futures ; cela ne concerne pas le simulateur C.

Les 4 bits par pixel donnent 16 niveaux d’anticrénelage, avec un volume limité
par le sous-ensemble. L’absence de compression évite un décodeur et un tampon
de décompression pour ces bitmaps. Le script ajoute à la sortie du convertisseur
le champ `static_bitmap = 1`, introduit après cette version de l’outil et présent
dans **LVGL 10.0.0-dev**. Les bitmaps et tables sont constants. Aucun fichier
du convertisseur ni de LVGL n’est modifié. Les ressources ne dépendent ni d’une
police installée sur le PC, ni de npm ou Python pendant le rendu ou la compilation CMake.

### Chiffres de l’horloge de veille (0.8.2)

`meshcore_clock_220` et `meshcore_clock_96` (Rajdhani Medium, 4 bpp) ne
contiennent que « 0-9 : - A M P » et l’espace : une police de 220 px pour
tout le jeu de caractères pèserait plusieurs mégaoctets. Elles viennent de
`tools/fonts/clock_font.py`, qui ne demande que Python 3 et Pillow (FreeType
embarqué), sans npm ni réseau :

```bash
python3 tools/fonts/clock_font.py
python3 tools/fonts/clock_font.py --check
```

Le script vérifie le SHA-256 du TTF, rend chaque glyphe, le recadre sur son
encre (la boîte de texte de Pillow ne l’est pas) et écrit le même format
`lv_font_fmt_txt` que `generate.py`, sans crénage. La hauteur de ligne est
celle des chiffres (aucun jambage) : un libellé de 220 px ne réserve pas
1,3 em de vide.

## Validation

- `meshcore_typography` vérifie les 156 glyphes de chaque ressource, leur bitmap,
  l’absence de carré et de fallback, puis les textes de `tests/font_samples.h`.
- `utf8_nfc`, enregistré lorsque Python 3 est disponible, vérifie l’encodage des
  sources de l’interface, des échantillons et du sous-ensemble. Le test C refuse
  également une configuration LVGL non UTF-8.
- `meshcore_home` et `meshcore_navigation` vérifient les polices effectivement
  appliquées, les limites des libellés et l’absence de chevauchement titre/texte,
  à 1280 × 720 et 320 × 480, ainsi que la navigation et le cycle de vie.
- `simulator_sdl` conserve les clics souris aux trois zooms et dessine chaque
  phrase avec les cinq polices. Il vérifie les limites logiques et la présence
  de pixels de texte dans le tampon SDL après rastérisation. Il respecte le
  format couleur courant (RGB565 dans cette configuration), sans le modifier.

Le rendu automatisé ne remplace pas l’appréciation de la lisibilité sur le vrai
Tab5, ni l’inspection visuelle des accents et du zoom 0,5 sur le bureau. Le firmware
matériel n’est pas modifié. Les limites des vérifications mémoire et l’absence
d’injection de panne d’allocation restent celles décrites dans le README principal.

## Vector Dots V3 — polices réellement rendues et substitutions

Le HTML validé ne contient ni `@font-face`, ni import de fonte. L'inspection
Chromium via `CSS.getPlatformFontsForNode` a identifié, sur le poste de référence,
**Bahnschrift** pour le titre et la marque, **Consolas** pour les libellés techniques,
et **Arial / Arial Bold** pour les valeurs. Rajdhani et IBM Plex Mono, présents
dans les listes CSS, ne sont donc pas les fontes effectivement utilisées ici.
Ces résultats dépendent des polices installées sur le poste du navigateur.

La V3 embarque des substitutions redistribuables, sans copier les fontes Microsoft :

| Rôle V3 | Ressource | Source | Taille |
| --- | --- | --- | --- |
| Grand titre industriel | meshcore_hero_52 | D-DIN Bold | 52 px |
| Marque et petits titres | meshcore_brand_20 | D-DIN Bold | 20 px |
| Texte technique | meshcore_mono_11 | Liberation Mono Regular | 11 px |
| Fil d'Ariane et unités | meshcore_mono_15 | Liberation Mono Regular | 15 px |
| Pied de page et petits détails | meshcore_mono_9 | Liberation Mono Regular | 9 px |
| Valeurs de télémétrie | meshcore_value_35 | Liberation Sans Bold | 35 px |

D-DIN provient du [dépôt source Datto](https://github.com/amcchord/datto-d-din),
commit `e199c8441e758d6e492cd01ef52c3c67ba4bae26`. Les TTF, `FONTLOG.txt`,
la notice OFL et la provenance sont conservés dans `d-din/`.
Copyright (C) 2017 Datto Inc. ; dessin Charles Nix / Monotype, distribué sous OFL 1.1.
Le nom des ressources générées est distinct du nom réservé D-DIN.
D-DIN ne contient pas U+2212 : le générateur inclut ce seul glyphe depuis Liberation
Sans Bold, dans les deux ressources D-DIN, sans fallback au rendu.

Liberation Mono Regular et Liberation Sans Bold **2.1.5** proviennent de la
distribution locale du projet [Liberation Fonts](https://github.com/liberationfonts/liberation-fonts).
Les fichiers inchangés et leur notice OFL 1.1 sont conservés dans `liberation/`.

1.0.9 : les chiffres en exposant (⁰, ⁴ à ⁹) et en indice, qu'aucune de ces polices
n'a, viennent d'un sous-ensemble de **Source Sans 3 SemiBold** (Adobe, OFL 1.1),
dans `source-sans-3/` avec sa licence et `SOURCE.txt` ; `tools/fonts/supplement.py`
s'en sert en dernier recours.
Copyright (c) 2010 Google Corporation ; Copyright (c) 2012 Red Hat, Inc.
Tous les fichiers sources sont vérifiés par SHA-256 dans le générateur.

Les six nouvelles ressources couvrent elles aussi les 156 glyphes du projet.
Elles passent les contrôles de bitmaps et d'accents français. Les petites tailles
utilisent les fontes de navigation existantes sur l'écran de compatibilité
320 × 480. Les ressources historiques sont conservées.

Le titre reprend la taille et le contraste du navigateur, mais D-DIN et Liberation
ne sont pas des reproductions exactes de Bahnschrift et Consolas. Le crénage,
la hauteur des capitales et l'anticrénelage LVGL/RGB565 peuvent différer.
