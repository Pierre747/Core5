# Carte hors ligne

La page **Carte** affiche une carte tactique sombre sur toute la page, derrière
le titre et l'état du module, avec des bords qui se fondent dans le fond. Tout
fonctionne sans réseau : les tuiles sont préparées une fois sur un ordinateur
puis copiées sur la microSD de la Tab5.

## Ce que l'on voit

- **Fond** : OpenStreetMap dans un style sombre CORE5 (eau et routes en violets
  froids, peu de libellés) avec un **ombrage du relief**.
- **Quadrillage** (graticule) : lignes de latitude et de longitude, une sur
  cinq plus marquée, avec leurs valeurs. Il reste au-dessus des tuiles, comme
  sur une carte militaire, et suffit seul quand une zone n'a pas de tuile.
- **Réticule** au centre, **échelle** (1, 2 ou 5 × 10ⁿ m), **coordonnées du
  centre** et niveau de zoom en bas à gauche, attribution
  « (c) OpenStreetMap • données ODbL » en bas à droite dès qu'une tuile est
  affichée (le glyphe © n'est pas encore dans la police mono : à ajouter à
  `tools/fonts/charset.txt` à la prochaine régénération).
- **Commandes** : glisser pour déplacer, **+ / −** ou double toucher pour
  zoomer (autour du point touché), ⌖ pour revenir au centre. Zoom 2 à 17.
- **Fondu** : quatre dégradés de la couleur de la page (`#080810`) vers la
  transparence, plus profond en haut pour garder le titre lisible.

Le centre de départ est provisoire : la **capitale du pays de la langue de
l'interface** (`meshcore_geo_capital`, Paris en français). Le GPS M003-V21 puis
une position saisie dans Options prendront le relais. **Une position par
défaut n'est jamais annoncée sur le réseau** : seules la position GPS et celle
saisie par l'utilisateur pourront partir dans les adverts
(`CMD_SET_ADVERT_LATLON`).

## Tuiles sur la microSD

```
/core5/maps/<z>/<x>/<y>.bin
```

Numérotation « slippy map » d'OpenStreetMap (Web Mercator, tuiles de
256 × 256). Chaque fichier : en-tête de 12 octets
`"C5T1" | largeur u16 LE (256) | hauteur u16 LE (256) | format u8 (1 = RGB565) | 3 × 0`
puis 256 × 256 pixels RGB565 little endian, ligne par ligne (131 084 octets).
Un fichier brut de 131 072 octets sans en-tête est aussi accepté. Tout autre
fichier est refusé et la zone passe au quadrillage.

Le firmware garde 32 tuiles décodées en cache (4 Mio, en PSRAM sur la Tab5),
assez pour une vue complète de 1280 × 720 ; une tuile absente est mémorisée
pour ne pas être recherchée à chaque image. La lecture se fait pendant le
dessin : suffisant pour commencer, un chargement en tâche de fond viendra si
la microSD s'avère trop lente.

Dans le **simulateur**, la microSD est un dossier : `$MESHCORE_SD`, sinon
`./sdcard` (ignoré par Git). Les tuiles vont donc dans `sdcard/core5/maps`.

## Préparer les tuiles (sur ton PC)

```fish
pip install playwright pillow
playwright install chromium
python3 tools/maps/build_tiles.py --around 44.4985,0.1660 --radius-km 25 \
    --zoom 8-14 --dry-run          # nombre de tuiles et place sur la carte
python3 tools/maps/build_tiles.py --around 44.4985,0.1660 --radius-km 25 \
    --zoom 8-14 --out sdcard/core5/maps --png assets/reference/tiles
```

- `--around lat,lon --radius-km` ou `--bbox ouest,sud,est,nord`.
- `--zoom 8-14` : 25 km autour de Marmande font environ 1 200 tuiles (160 Mo) ;
  chaque niveau de plus multiplie par quatre (z15 ≈ 640 Mo de plus).
- `--png` écrit aussi des PNG pour la maquette HTML (dossier `tiles/` à côté de
  la page).
- Les tuiles déjà présentes sont gardées (`--force` pour les refaire).

Le rendu passe par MapLibre GL JS dans un Chromium sans fenêtre, avec le style
`tools/maps/core5_dark_style.json` (schéma OpenMapTiles) :

| Couche | Source | Licence |
| --- | --- | --- |
| Routes, eau, bâtiments, lieux… | OpenFreeMap (tuiles vectorielles OpenMapTiles, sans clé) | données © OpenStreetMap, ODbL |
| Relief ombré | AWS Terrain Tiles, encodage *terrarium* | données publiques (SRTM, etc.), attribution Mapzen |
| Polices des libellés | OpenFreeMap (Noto Sans) | OFL |

Pour une grande zone, mieux vaut héberger sa propre source (planète
OpenMapTiles d'OpenFreeMap) et la passer avec `--source-url`, pour ménager
les serveurs publics. CARTO Dark Matter a été écarté : ses tuiles demandent
désormais une clé et des conditions d'utilisation.

`tools/maps/tile_codec.py` convertit une image en `.bin` (avec un léger
tramage qui évite les bandes du 16 bits dans les dégradés) ; `--selftest` le
vérifie, et ctest le lance quand Pillow est installé.

## Maquette HTML

La maquette dessine la même carte (quadrillage, réticule, échelle, fondu par
`mask-image`) et charge `tiles/<z>/<x>/<y>.png` à côté de la page. Publiée
seule, elle n'a pas ces fichiers et montre le quadrillage ; avec les PNG de
`--png`, elle montre la vraie carte (ouverte en local, ou republiée avec les
tuiles comme fichiers de l'artifact).
