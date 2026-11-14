# Mission 9 — contrôle visuel Vector Dots V3

État : **publication de Vector Dots V3 autorisée par le propriétaire**.
Branche cible : `dev/vector-dots-v3`. Ce rapport conserve les contrôles visuels
et techniques effectués avant publication. La validation technique et
l’autorisation de publication restent deux décisions distinctes.

## Référence et méthode

Le CSS, le HTML et le JavaScript du fichier approuvé ont été lus intégralement.
Une copie inchangée est conservée dans
[`assets/reference/meshcore_tab5_vector_dots_mockup.html`](../../assets/reference/meshcore_tab5_vector_dots_mockup.html).
SHA-256 : `a94edd42315800840ba3e70753faba26b2931bc226a17cb5c0a7207541fcf647`.

La capture Chromium montre le panneau du HTML original à **1280 × 720**.
Seule son enveloppe d'affichage est normalisée : largeur du panneau/conteneur,
hauteur, marges extérieures et masquage des commandes situées hors panneau.
Le CSS intérieur, les textes, les polices de substitution et les animations
ne sont pas remplacés. Les mesures DOM et les fontes réellement utilisées
proviennent de DevTools, dans [browser-metrics.json](browser-metrics.json).

Le simulateur est capturé dans son vrai tampon SDL **RGB565 1280 × 720**,
avec l'horloge LVGL pilotée pour les étapes d'ouverture. Le curseur souris est
masqué uniquement par l'outil de capture. Les images ont été inspectées et
comparées ; il ne s'agit pas d'une validation manuelle F5 sur le bureau ni
sur le matériel Tab5.

- [Comparaison côte à côte](comparison.png), chaque panneau conservant ses 1280 × 720 pixels.
- [HTML original](reference-1280x720.png).
- [Simulateur natif](native-1280x720.png).
- [Ouverture : 0, 250, 500, 800, 1200 et 2800 ms](opening.png).
- Autres rubriques : [Messages](messages-1280x720.png), [Contacts](contacts-1280x720.png),
  [Carte](map-1280x720.png), [Réglages](settings-1280x720.png).

Les deux scènes côte à côte ne prétendent pas partager la même phase de radar
ou de respiration : le navigateur conserve son horloge réelle, le simulateur
utilise une horloge déterministe. La planche d'ouverture montre six instants
réellement rendus ; elle n'est pas un enregistrement vidéo.

## Comparaison des huit zones

| Zone | HTML mesuré à 1280 × 720 | LVGL et comparaison |
| --- | --- | --- |
| Barre supérieure | Bas à y = 72,8 ; marque à gauche, simulation à droite | Bas à y = 73 ; logo losange, marque, sous-titre et indicateurs repris. Halo moins diffus. |
| Navigation gauche | Largeur 108,6 ; boutons de 52 px | Largeur 109 ; boutons de 52 px, contour violet et trait de sélection. Cinq icônes : Accueil, Messages, Contacts, Carte, Réglages. La barre inférieure a disparu. |
| Identifiant et terminal | Début du contenu x = 160,7 ; identifiant y = 113,7 ; terminal y = 145,4 | Début x = 161, identifiant y = 114, terminal dans la même bande. Séparateur et indication SECURE DATA LINK conservés. Fonte mono redistribuable. |
| Grand titre | RADAR SYSTEM blanc lavande, taille CSS 51,2 px | D-DIN Bold 52 px, espacement 6 px. L'encre visible occupe pratiquement la même boîte : écart horizontal de quelques pixels, hauteur comparable. |
| SCAN ACTIVE | À droite du titre, deux ondes et point lumineux | Même zone, deux ondes de 2,8 s décalées de 1,4 s. Le point et ses ondes sont réellement dessinés et animés. Halo plus sobre. |
| Trois cartes | y = 299,2 ; largeur 340,8 ; hauteur 97 ; écart 22,4 | y = 299 ; largeur 341 ; hauteur 97 ; écart 22. Libellés, valeurs et unités repris ; révélation et balayage actifs. Le dégradé est vertical et les faibles niveaux lumineux sont quantifiés par RGB565. |
| Deux modules inférieurs | y = 422,9 ; largeurs 635,7 et 410,1 ; hauteur 261,6 | y = 423 ; partage 1,55:1, hauteur 262. Radar à gauche, NODE TELEMETRY à droite. La détection, les cinq nœuds, la décroissance et les échos V2 sont conservés. |
| Pied technique | Début y = 676,3, hauteur 42,7 | Début y = 676, hauteur 43. Deux mentions techniques discrètes ; les petits glyphes diffèrent légèrement. |

Les coordonnées des cartes, du module inférieur et du rail font désormais
partie des tests de non-régression à 1280 × 720. La compatibilité des limites
d'objets et des cinq rubriques est également contrôlée à 320 × 480.

## Typographie et couleurs

Le navigateur utilise réellement **Bahnschrift**, **Consolas** et **Arial**,
pas les noms Rajdhani/IBM Plex Mono placés en tête des listes CSS : le document
ne charge aucune fonte web. Cette observation dépend des fontes du poste.

Les ressources natives utilisent **D-DIN Bold**, **Liberation Mono Regular** et
**Liberation Sans Bold**, sous OFL 1.1. Les TTF, notices, empreintes et instructions
de génération sont conservés. Tous les choix restent centralisés dans
`meshcore_typography.c`. Les fontes historiques sont préservées.
Voir le [rapport des fontes](../../assets/fonts/README.md#vector-dots-v3--polices-réellement-rendues-et-substitutions).

Le fond `#080811`, le titre `#f3efff`, les lavandes `#c4a1ff`/`#bc9eff`,
les violets et les points bleutés reprennent la palette de référence.
Le rendu logiciel RGB565 ne peut pas conserver les faibles écarts chromatiques
et l'anticrénelage d'un navigateur RGB888. Les glyphes, certains espacements et
la diffusion lumineuse ne sont donc pas identiques au pixel près.

## Animations effectivement intégrées

| Effet | Comportement natif |
| --- | --- |
| Terminal | Un caractère toutes les 48 ms ; tampon borné ; curseur de 1050 ms. |
| Cartes | Départs à 100, 270, 440 ms ; découpage progressif de 650 ms et balayage lumineux de 670 ms. Courbe de révélation `cubic-bezier(.2,.75,.25,1)`. |
| Titre | Opacité et déplacement vertical de 9 px, 500 ms, courbe CSS ease. |
| Description | 650 ms après un délai de 150 ms. |
| Modules inférieurs | Opacité et déplacement de 700 ms après 480 ms. Application aux objets et au dessin radar pour éviter les grands calques temporaires. |
| SCAN ACTIVE | Deux ondes circulaires de 2800 ms, décalées de 1400 ms ; point lumineux central. |
| Radar | Rotation de 12000 ms, état de détection V2 conservé ; décor fixe précalculé, faisceau et échos toujours animés. |
| Vector Dots | Respiration et faible déplacement continus, champ partagé qui ne redémarre pas entre les pages. Jusqu'à huit ondes locales d'interaction, durée 1500 ms. |
| Navigation | Réouverture animée de la rubrique sélectionnée ; les minuteurs des autres espaces de travail sont suspendus. Survol, pression et focus visibles. |

La résolution du minuteur d'ouverture est de 16 ms ; le rendu peut regrouper
les mises à jour selon le rafraîchissement SDL. Les durées sont fondées sur le
temps écoulé, sans rallonger les séquences lorsqu'une image arrive en retard.
La copie exacte du filtre CSS `brightness(2)` et des halos/text-shadow floutés
reste une limite ; le découpage et le balayage lumineux ne sont pas remplacés
par des cartes statiques. Une diffusion plus forte pourrait être obtenue par
des masques de halo précalculés, à réévaluer après cette validation graphique.

## Mémoire et performances

Le champ d'arrière-plan utilise un tampon A8 de **640 × 360 (225 Kio)**,
réutilisé et agrandi par LVGL. Les coordonnées des points restent calculées
dans la résolution logique native. Le décor fixe du radar utilise un masque
A8 de **256 × 256 (64 Kio)**. Les deux représentent **289 Kio** par navigation
avec son radar, hors objets, fontes et tampons SDL.

Cette réduction des commandes de dessin conserve les effets dynamiques et
évite des milliers de petites commandes par image. Aucun tampon applicatif
n'est alloué à chaque image. La mise à jour du champ est regroupée sur 33 ms ;
les ondes d'interaction utilisent un tableau borné de huit entrées.

Les masques et les minuteurs sont libérés à la destruction et les entrées
correspondantes du cache d'images sont évincées. L'API d'éviction du cache de
cette révision LVGL 10-dev est actuellement dans un en-tête interne ; ce point
sera à vérifier lors d'un changement de version de LVGL. Aucun fichier tiers
n'a été modifié.

La dernière série SDL de 60 images par zoom mesure un p95 de
**31,7 ms à 1,0**, **24,3 ms à 0,75** et **30,7 ms à 0,5**, avec un budget
de 40 ms. Un pic isolé de **43,6 ms** a été observé au zoom 1,0.
Ces mesures incluent le fond et les effets actifs, dans cet environnement,
avec les assertions mémoire LVGL activées. Elles ne garantissent pas le débit
sur le Tab5 ni sur un autre poste.

## Vérifications exécutées

- CMake et compilation native : réussis, sans nouvel avertissement dans le journal final.
- `ctest --test-dir build --output-on-failure` : **8/8 réussis**.
- Construction séparée `build/sanitizers`, allocateur C pour les allocations LVGL : **8/8 réussis sous ASan/UBSan**.
- Exécution hors sandbox avec `ASAN_OPTIONS=detect_leaks=1` et `UBSAN_OPTIONS=halt_on_error=1` : **8/8 réussis**, y compris LeakSanitizer.
- `python3 tools/fonts/generate.py --check` : reproduction déterministe réussie.
- Contrôles NFC, glyphes français, absence de placeholder, navigation, radar et rendu SDL : inclus dans CTest.
- Redémarrages répétés, destruction pendant l'ouverture, suppression individuelle du radar et d'un de ses libellés, débordement de l'horloge et retour au nombre initial de minuteurs : vérifiés.
- `git diff --check`, syntaxe des outils de capture et comparaison du fichier HTML conservé avec l'original : réussis.

ASan a détecté, pendant l'optimisation, une mauvaise taille du rectangle source
d'image agrandie. Le rectangle a été corrigé pour correspondre au tampon avant
mise à l'échelle ; les tests instrumentés de rendu ont ensuite tous réussi.
Les tests ne simulent pas systématiquement les pannes d'allocation et ne remplacent
pas les essais sur matériel. Les données radio restent fictives.

`build/`, `bin/main`, la résolution logique, le zoom de fenêtre et le workspace
F5 restent disponibles. Les sanitizers ne sont pas imposés au firmware et les
cibles de test instrumentées ne remplacent pas le binaire natif F5.

## Fichiers concernés

- `src/ui/meshcore_chrome.c/.h` : logo, barre supérieure, pied et icônes natives.
- `src/ui/meshcore_workspace.c/.h` : composition commune, terminal, cartes, indicateur et séquences d'ouverture.
- `src/ui/meshcore_motion.c/.h` : fond partagé, masques réutilisés et interactions locales.
- `meshcore_home.c`, `meshcore_navigation.c`, `meshcore_ui_common.c` : intégration et disposition.
- `meshcore_map.c`, `meshcore_settings.c` : adaptation des contenus conservés à leur module inférieur.
- `meshcore_radar.c/.h` : présentation V3, masque décoratif et opacité ; logique de détection conservée.
- `meshcore_typography.c/.h`, `src/ui/fonts/`, `assets/fonts/`, générateur et notices : ressources redistribuables.
- `CMakeLists.txt`, tests de l'accueil, navigation, fontes, rendu, mouvement et nouvel espace de travail.
- `assets/reference/`, ce rapport, les captures et les outils de reproduction.

## Reproduction des captures

Après compilation native :

```bash
mkdir -p build/vector-v3-review
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software \
  build/tests/capture_vector_v3 build/vector-v3-review
MESHCORE_BROWSER=/path/to/chromium node tools/capture_reference.cjs
python3 tools/compose_vector_review.py
```

Le second outil nécessite un navigateur Chromium local ; le troisième utilise
Pillow uniquement pour convertir et assembler les captures. Aucune de ces
étapes n'est une dépendance du simulateur. Dans un environnement restreint,
le navigateur et LeakSanitizer peuvent nécessiter une exécution hors sandbox.

**Le propriétaire a autorisé le commit et le push sur `origin dev/vector-dots-v3`.
Cette autorisation ne comprend ni fusion vers `main`, ni pull request automatique.**
