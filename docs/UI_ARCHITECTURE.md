# Tableau de bord et radar — Missions 7 et 8

Cette étape concerne exclusivement le simulateur graphique. Les points du radar
sont cinq positions déterministes de démonstration. Ils ne sont ni des mesures
radio, ni des positions géographiques. Aucune connexion réseau, LoRa, UART, USB
ou BLE n’est implémentée. La Carte et les fonctions matérielles sont indisponibles.

## Organisation des modules

| Module `src/ui/` | Responsabilité |
| --- | --- |
| `meshcore_navigation.c/.h` | Cinq onglets natifs LVGL, sélection et synchronisation de visibilité de l’Accueil |
| `meshcore_home.c/.h` | Assemblage de l’en-tête, du radar, des informations simulées et du pied de page |
| `meshcore_radar.c/.h` | Dessin, données illustratives bornées, balayage, timer et diagnostic d’état |
| `meshcore_map.c/.h` | Carte : tuiles, graticule, notes, position (GPS, fixe, pointée), toucher, appui long et fiche de coordonnées |
| `meshcore_map_acquire.c/.h` | Séquence d'acquisition tactique pendant l'arrivée des tuiles |
| `meshcore_map_reticle.c/.h` | Viseur tactique de la position (verrouillage, pulsation, plaque) et carré de l'appui long |
| `meshcore_map_draw.c/.h` | Petites primitives de dessin partagées par la séquence et le viseur |
| `meshcore_settings.c/.h` | Options : trois familles (cartes du haut) et leurs sections |
| `meshcore_gps_link.c/.h` | Relie le récepteur GPS (`app/meshcore_gps`, trames NMEA lues par `app/meshcore_nmea`) à la carte : position, perte du fix, heure UTC |
| `meshcore_options_icons.c/.h` | Icônes des trois familles d'Options, en traits, à toute taille |
| `meshcore_form.c/.h` | Briques des sections d'Options : section, ligne, texte, bouton, interrupteur, curseur, pas à pas, confirmation en deux touchers |
| `meshcore_device.c/.h` | Réglages CORE5 en vigueur (`meshcore_prefs`), enregistrés sur la microSD, et leurs effets : filtre de nuit, voile ou rétroéclairage, veille, verrouillage, Bluetooth |
| `meshcore_device_settings.c/.h` | Sections Affichage et verrouillage, Bluetooth, Outils (sauvegardes, journaux), Mise à jour |
| `meshcore_mesh_settings.c/.h` | Sections Radio LoRa (éditeur) et Contacts (ajout automatique, suppression des inactifs) |
| `meshcore_ui_common.c/.h` | Création contrôlée des surfaces, panneaux et libellés |
| `meshcore_typography.c/.h` | Sélection centralisée des polices existantes, sans nouvelle ressource |

### Options

Les trois tuiles du haut sont les familles : une icône dessinée
(`meshcore_options_icons.c` : écran et cadenas, engrenage, flèche circulaire)
et un nom, sans valeur (ÉCRAN, SYSTÈME, MISE À JOUR en 320 × 480). Un toucher
montre une famille seule, depuis son début ; sa tuile se remplit de violet
avec un bord clair. Sous les tuiles, un bandeau fixe (il ne défile pas avec la
liste) répète l'icône, le nom et le contenu de la famille, avec une pointe
sous sa tuile. La famille reste choisie d'un onglet à l'autre.

- **AFFICHAGE ET VERROUILLAGE** : thème (violet ou
  vision nocturne, un filtre rouge `LV_BLEND_MODE_MULTIPLY` sur la couche
  système), son, clavier AZERTY / QWERTY / QWERTZ (tous les claviers créés
  ensuite), langue, horloge 24 h ou 12 h, fuseau, heure automatique ou
  manuelle, rétroéclairage 10 à 100 %, veille et verrouillage après un temps
  sans toucher (`lv_display_get_inactive_time`). Veille : écran noir, le
  premier toucher réveille sans rien déclencher ; verrouillage : deux touchers
  en moins de 450 ms.
- **SYSTÈME** : Profil Mesh, Radio
  LoRa, Contacts, Wi-Fi, Bluetooth (clavier et souris BLE HID), GPS et
  position fixe, Carte, Outils, Sauvegardes, Journaux.
- **MISE À JOUR** : version installée, recherche simulée ;
  les Releases GitHub et l'OTA arrivent à l'étape 2.

Les réglages vont dans `core5/config/prefs.txt` (`clé=valeur`), les
sauvegardes dans `core5/backup/core5-sauvegarde-NNN.txt`, les journaux dans
`core5/logs/core5-journal-NNN.txt`. Ni sauvegarde ni journal ne contient de
clé API, de mot de passe Wi-Fi ou de clé de canal : `meshcore_logbook` efface
la valeur de `key=`, `apikey=`, `password=`, `psk=`, `secret=` et `token=`
dans chaque ligne. Les actions qui effacent ou envoient à la radio
(RÉINITIALISER, RESTAURER, APPLIQUER, SUPPRIMER) demandent **CONFIRMER**
dans les 4 s.

La navigation est **Accueil / Messages / Contacts / Carte / Réglages**.
`MESHCORE_TAB_MAP` remplace `MESHCORE_TAB_NETWORK`, sans alias obsolète.
Messages et Contacts restent des pages provisoires avec titre Oxanium et texte
Rajdhani Regular. La section Réseau se trouve uniquement dans Réglages :
connexion au module radio, configuration MeshCore, paramètres LoRa et informations
de connexion. Ce sont des libellés indisponibles, pas de faux interrupteurs.

Le fond `#0B0B10`, le violet `#A855F7`, Oxanium SemiBold, Rajdhani Regular et
Rajdhani Medium sont conservés. Les textes sont en UTF-8 NFC. Rajdhani Medium
reste réservé aux libellés de navigation ; les nouveaux textes courants utilisent
Rajdhani Regular. Aucun changement des polices générées ou de leur sous-ensemble.

## Composition et adaptation

L’Accueil utilise un en-tête discret « MeshCore T5 », une zone centrale flexible,
quatre lignes de statut et un pied de page indiquant la nature fictive des nœuds.
Les indicateurs `MODE // SIMULATION`, `SCAN // ACTIVE`, `NODES // 05` et
`MAP // OFFLINE` remplacent le panneau technique encadré. Le fond reste transparent,
sans bordure ni ombre ; seuls quelques dots et micro-séparateurs verticaux habillent
les libellés. L’en-tête porte un petit trait et trois dots, sans badge supplémentaire.
Les indicateurs décrivent la démonstration, pas un matériel : `MAP // OFFLINE`
signifie que la carte est inactive, et `05` désigne le jeu fixe de cinq nœuds fictifs.
À 1280 × 720, le radar domine à gauche et les lignes de statut forment un groupe
court centré verticalement à droite, entouré d’espace vide. À 320 × 480, l’ensemble
se dispose en colonne, avec les quatre indicateurs et le radar dans l’espace disponible.
Les rayons et positions sont calculés à partir de la surface effective du radar.

La Carte utilise une grille sans tuiles, sans coordonnées et sans téléchargement.
Son conteneur est distinct du texte de réservation pour préparer un futur contenu
cartographique. La page Réglages masque les statuts répétés sur petit écran,
puisque toute la section y est déjà indiquée indisponible. Les textes se replient
dans leur largeur. La barre inférieure reste hors des pages et toujours accessible.

Le choix compact dépend de la résolution logique lors de la création. Le zoom
SDL change uniquement la fenêtre : **1280 × 720**, **960 × 540** ou **640 × 360**,
pour les facteurs 1, 0,75 et 0,5. Il ne change pas la composition logique du Tab5.
La fenêtre native reste non redimensionnable. Les tests construisent séparément
l’interface à 320 × 480 pour conserver cette compatibilité.

## Dessin et cadence du radar

Un seul objet dessine les quatre cercles fins, les axes, 24 graduations, huit
triangles d’opacités décroissantes formant une traînée de 32 degrés, le rayon et
les échos des nœuds. Le rayon comporte un trait lumineux fin et un halo très léger.
Les primitives `lv_draw_arc`, `lv_draw_line`, `lv_draw_triangle` et `lv_draw_rect`
sont les API publiques de **LVGL 10.0.0-dev** présent dans le dépôt. Aucune API
privée, vidéo, texture précalculée ou nouvelle bibliothèque graphique n’est utilisée.

Le timer est fixé à **40 ms**, soit au plus **25 mises à jour/s**. Le tour dure
**12 secondes**. Le mouvement repose sur le temps écoulé, pas sur le nombre de
passages dans la boucle principale : il évite la dérive lorsque le rendu prend
plus longtemps. La reprise remet l’origine temporelle à l’instant présent, en
conservant la phase du balayage ; le temps passé sur les autres pages n’est pas
rattrapé. L’arithmétique des ticks non signés gère leur retour à zéro.

La cadence a été validée par la mesure de 60 images par zoom, avec SDL `dummy`,
rendu logiciel et horloge LVGL simulée. Dernière mesure native de la mission 8 :

| Zoom | Médiane par passage | 95e percentile | Maximum | Budget |
| --- | ---: | ---: | ---: | ---: |
| 1,0 | 11,707 ms | 13,497 ms | 16,095 ms | 40 ms |
| 0,75 | 3,835 ms | 5,692 ms | 7,753 ms | 40 ms |
| 0,5 | 3,031 ms | 3,952 ms | 5,692 ms | 40 ms |

Ces temps mesurent le traitement de `lv_timer_handler()` avec rendu SDL sur
l’hôte de développement, pas le rafraîchissement physique d’une dalle. Ils
valident la marge pour 25 Hz sur cet hôte, sans garantir la cadence du futur Tab5.
Le test rapporte les temps sans seuil de performance bloquant, afin de ne pas
dépendre de la charge du système. La fluidité perçue reste à examiner avec F5.

Le timer n’invalide que les limites du radar. Le test SDL vérifie que les
invalidations périodiques ne touchent ni l’en-tête, ni les informations, ni la
navigation. LVGL redessine les primitives nécessaires dans cette zone ; SDL peut
néanmoins présenter son tampon complet, selon son pilote.

## Détection et rémanence des nœuds

Les positions restent fixes et déterministes ; c’est leur apparence qui change.
Au repos, le point a une opacité de 12/255 et aucun halo permanent. Le passage
du rayon déclenche une luminosité maximale de 255/255 et une onde fine. La
luminosité descend selon une enveloppe quadratique sur **1 800 ms**, puis revient
au niveau de repos. L’onde s’agrandit et perd son opacité sur **1 200 ms** ; elle
disparaît ensuite complètement. Son rayon est adapté à la taille du radar et à
la proximité des bords pour conserver le cercle entier dans les limites de l’objet.

Chaque nœud possède une enveloppe dans un tableau fixe de huit emplacements au
maximum, inclus dans l’allocation d’état existante. Il n’y a ni objet, ni animation
LVGL, ni timer supplémentaire par nœud. Le timer de balayage fait évoluer tous
les âges et n’invalide que le radar, comme auparavant. Les effets se figent avec
le balayage hors Accueil et reprennent sans vieillissement pendant la pause.

Le relèvement de chaque position est calculé une fois lors du remplacement des
données, avec l’API publique entière `lv_atan2` de LVGL. Le point central `(0,0)`
est traité explicitement, sans appeler `atan2(0,0)`. La détection porte sur
l’intervalle parcouru par le rayon, pas sur une égalité d’angle à chaque image :
elle fonctionne au passage de 360 à 0 degrés et après un retard de plusieurs
images ou tours. Un même passage ne redéclenche pas l’écho à l’image suivante. Un retard
important garde l’âge du dernier passage réel dans la simulation, sans créer
de flash tardif pour un événement déjà expiré. Les compteurs et âges sont bornés.

`meshcore_radar_echo_snapshot()` expose une copie des valeurs de l’enveloppe
utilisée par le dessin, sans révéler de pointeur interne. Les tests peuvent ainsi
contrôler l’âge, le nombre de passages, l’opacité et la progression de l’onde.
Un remplacement valide des positions réinitialise les échos ; une entrée invalide
ne change ni le jeu précédent ni ses enveloppes.

## Visibilité et navigation

`meshcore_navigation_select()` contrôle l’indice et sélectionne un onglet sans
animation. Les appels natifs valides à `lv_tabview_set_active()` restent utilisables,
y compris avec animation. Les événements de valeur, de défilement et de disposition
synchronisent le radar. La pile des pages (`lv_tabview_get_content`) a
`LV_DIR_NONE` comme direction de défilement : on change de page uniquement par la
navigation. Un glissement, une molette ou un défilement de focus ne peut donc plus
faire glisser la pile vers une autre page que l’onglet sélectionné, ce qui laissait
des panneaux « fantômes » ; `lv_tabview_set_active()` continue de la faire défiler.

## Défilement, pointeur et panneaux (correctif d’interactions)

Causes identifiées dans le simulateur (CachyOS, GNOME/Wayland) :

1. la molette créait un *encodeur* LVGL (`lv_sdl_mousewheel_create`, mode
   `LV_SDL_MOUSEWHEEL_MODE_ENCODER`) rattaché au groupe par défaut : chaque cran
   déplaçait le focus clavier, d’abord sur les boutons de navigation, au lieu de
   faire défiler quoi que ce soit ;
2. les zones défilantes (`meshcore_ui_scroller`) n’étaient pas cliquables : LVGL
   attribuait l’appui à la page, non défilante, et cherchait la zone à faire défiler
   parmi ses parents, jamais parmi ses enfants ; le glissement restait sans effet ;
3. la pile des pages restait défilable : un défilement de focus pouvait la déplacer
   vers une autre page que l’onglet sélectionné.

Corrections :

- `src/hal/hal.c` ne crée plus l’encodeur. `src/simulator_input.c` installe un
  filtre SDL : la molette (y compris `preciseY` d’un pavé tactile) est appliquée par
  un timer LVGL à la zone sous le pointeur ; Échap ferme le panneau du dessus ; Tab
  ne promène plus le focus sur toutes les pages. Les coordonnées sont divisées par le
  zoom de fenêtre comme celles de la souris LVGL.
- `meshcore_input_wheel()` (`src/ui/meshcore_input.c`) cherche l’objet sous le point
  comme le ferait un appui (calques système, haut, écran ; objets cliquables), puis le
  premier ancêtre qui défile sur cet axe et déborde. Arrivé en butée, rien ne bouge : le
  défilement n’est pas transmis au conteneur extérieur. Sans zone à faire défiler,
  la molette est confiée à l’objet inscrit par `meshcore_input_set_wheel_object()`
  (la carte, qui zoome autour du pointeur).
- `meshcore_ui_scroller()` rend la zone cliquable et sa barre manipulable : un appui
  dans les 14 px de droite (le rail) retient le pointeur (`lv_indev_wait_release`) et un
  timer de 10 ms fait suivre le contenu jusqu’au relâchement, sans clic.
- `src/ui/meshcore_overlay.c` recense les panneaux, menus et éditeurs ouverts, quel
  que soit le module (Carte, Wi-Fi, nom du nœud, canal, fiche de nœud, QR, scanner,
  menus de Messages et de Contacts). Chaque module le prévient à l’ouverture et à la
  fermeture. Le registre ferme ce qui appartient aux pages quittées, ferme le dessus
  sur Échap, traite l’appui sur le voile, et demande « Abandonner la saisie ? » si un
  texte saisi serait perdu ; un changement de page est alors suspendu jusqu’au choix.
  À la fermeture, le focus revient au bouton d’ouverture, sinon à un objet invisible
  du groupe : les touches du clavier n’atteignent jamais un champ caché. Une racine
  supprimée quitte le registre d’elle-même.
- `meshcore_keyboard_set_target()` donne aussi le focus du groupe au champ : le
  clavier de l’ordinateur écrit là où écrit le clavier CORE5.

### Champs de saisie (`meshcore_field.c`, `meshcore_clipboard.c`)

Tous les `lv_textarea` passent par `meshcore_field_setup()` (nom du nœud, saisie et
mot de passe de room de Messages, nom et clé de canal, clés API, mot de passe Wi-Fi) :

- sélection LVGL activée (glissement), dessinée en violet par l’étiquette du champ ;
- commandes copier, couper, coller, tout sélectionner, curseur et sélection avec Maj
  (`meshcore_field_command`), déclenchées dans le simulateur par le filtre SDL ;
- un gestionnaire `LV_EVENT_INSERT` supprime la sélection avant toute insertion, et un
  gestionnaire `LV_EVENT_KEY` en prétraitement la supprime sur Retour arrière ou Suppr ;
  le clavier CORE5 utilise `meshcore_field_erase_selection()` pour sa touche d’effacement ;
- deux icônes enfants flottantes, dessinées en traits (œil, presse-papiers) sans glyphe
  de police, cibles de 36 px (26 px en compact) ; le remplissage droit du champ s’agrandit
  pour que le texte ne passe jamais dessous ; leurs appuis ne remontent pas au champ ;
- champs sensibles : mode mot de passe par défaut, bascule par l’œil en conservant
  curseur et sélection, copie et coupe refusées, `meshcore_field_mask()` à la fermeture ;
  le texte collé perd ses retours à la ligne et ses espaces extérieurs ; les tampons
  temporaires sont effacés après usage.

Le presse-papiers est une interface (`meshcore_clipboard_backend_t`) : SDL2 dans le
simulateur (X11 et Wayland), mémoire vive par défaut sur la Tab5. Le texte lu est
borné à 511 octets : un texte plus long n’est pas collé plutôt que tronqué.

Tous ces mécanismes reposent sur les événements de pointeur de LVGL : sur la Tab5,
le pilote tactile produit les mêmes appuis et glissements. Seuls la molette, Échap et
Tab sont propres au simulateur ; un geste « retour » pourra appeler
`meshcore_overlay_escape()`.

Le radar est autorisé à fonctionner uniquement si l’Accueil est sélectionné
**et** visible dans l’arbre LVGL. Il est suspendu dès qu’un autre onglet est
sélectionné et reprend lorsque l’Accueil redevient visible. Le callback du timer
vérifie également la visibilité avant de travailler. Un timer en pause ne met
pas à jour la phase et n’invalide aucune surface. Il n’y a pas de polling propre
au radar sur les pages Messages, Contacts, Carte ou Réglages.

## Mémoire, données et destruction

Les API sont appelées sur le thread LVGL, avec des objets vivants. Le radar
possède un état de taille fixe, alloué et vérifié à sa création, et **un timer**.
Le tableau de données réserve au maximum huit positions. Les descriptions de
dessin sont locales à la pile : aucune allocation, construction d’objet ou
copie de texte n’est faite par notre code à chaque image. LVGL conserve toutefois
sa propre gestion des tâches et des tampons de dessin : cette règle ne signifie
pas que ses implémentations internes n’allouent jamais pendant le rendu.
La mission 8 ajoute uniquement huit petits états d’écho dans cette même allocation
initiale ; elle ne multiplie pas les allocations ou les timers.

`meshcore_radar_set_nodes()` accepte un tableau de coordonnées cartésiennes
illustratives, en millièmes du rayon. Il contrôle le nombre, la présence du tableau,
les coordonnées dans `[-1000, 1000]` et leur appartenance au disque. La validation
est complète avant copie. Aucun pointeur de données externe n’est conservé.
Un nombre nul vide les points. Une entrée invalide renvoie `false` sans remplacer
le jeu valide. Cette interface pourra recevoir ultérieurement des données
préparées par une couche distincte ; elle n’effectue aucune géolocalisation.

Le radar démarre en pause ; l’Accueil assemblé attend que son hôte confirme sa
visibilité. La navigation réserve son `user_data` pour un pointeur enfant Accueil,
et l’Accueil réserve le sien pour le radar. Ces références empruntées sont
effacées avant la destruction des enfants. Des callbacks de suppression des
enfants les effacent également si un enfant est supprimé individuellement.
Ne pas remplacer ces champs `user_data` depuis du code extérieur.

L’événement `LV_EVENT_DELETE` du radar efface son pointeur d’état, détruit le timer,
puis libère l’état une seule fois. Les objets et callbacks enfants restent gérés
par LVGL. La destruction d’un radar, d’un Accueil, de la navigation ou de l’affichage
ne laisse aucun timer actif associé. Ne jamais réutiliser un pointeur d’objet
après sa suppression ; les accès de diagnostic doivent précéder celle-ci.

Les constructeurs et inscriptions de callbacks sont vérifiés. Les échecs
d’assemblage suppriment le sous-arbre déjà créé. Les limites antérieures restent
applicables : pas d’injection d’épuisement mémoire et pas de garantie de récupération
si une allocation interne à un constructeur LVGL échoue avant son retour.

## Tests exécutés

- `interactions_<largeur>x<hauteur>_z<zoom>` (`tests/test_interactions.c`) : six
  configurations (1280 × 720 et 320 × 480, zooms 1, 0,75 et 0,5), chacune dans son
  processus, pilotées par de **vrais événements SDL** (mouvement, boutons, molette,
  touches, texte) passés par le filtre du simulateur et le pilote SDL de LVGL :
  défilement sous le pointeur, indépendance navigation/page, molette sans effet sur la
  navigation, glissement (y compris depuis un bouton, sans le déclencher), rail,
  panneau Carte (molette dans le panneau sans toucher la page, appui extérieur,
  Échap, fermeture à chaque changement de page), clé saisie au clavier puis
  changement de page avec confirmation (Échap, CONTINUER, ABANDONNER, champ effacé,
  focus rendu), historique de conversation, feuille de canal, QR de Contacts,
  zoom de la carte à la molette, toucher de la carte (glissement jamais pris pour un
  toucher, attente du double toucher, position pointée et viseur, double toucher qui
  zoome sans pointer), appui long et fiche de coordonnées (COPIER puis Ctrl+V dans la position fixe, toucher à côté, Échap,
  POSITIONNER ICI, fermeture au changement de page), Tab, 60 changements de page rapides, aucune
  interception invisible des appuis, `lv_mem_test()`. Champs : Ctrl+A/C/X/V,
  Ctrl+Inser, Maj+Inser, Maj+Suppr, Maj+flèches, Début/Fin, Retour arrière sur une
  sélection, sélection au glissement, icône de collage, collage nettoyé dans une clé,
  copie et coupe refusées (même en clair), œil (texte, curseur et sélection gardés),
  touche du clavier CORE5 sur une sélection, masquage à la fermeture, aucune clé dans
  les journaux LVGL, presse-papiers en mémoire vive de la Tab5.

- `meshcore_home` : titre, quatre indicateurs, absence de panneau opaque/encadré,
  polices, couleurs, limites
  récursives et tailles du radar ; 100 créations/destructions par résolution.
- `meshcore_navigation` : cinq libellés, Carte en quatrième position, absence
  de Réseau dans la barre, section Réseau et ses quatre rubriques dans Réglages ;
  clics, appels natifs, défilement, transitions animées, 4 000 changements rapides,
  arrêt/reprise, suppression pendant une transition et suppression individuelle
  des enfants. Les deux résolutions sont contrôlées.
- `meshcore_radar` : données validées/copiées, conservation du jeu après erreur,
  remise à zéro, pause/reprise sans saut, tour complet, débordement normal du compteur
  de ticks, 100 cycles de création/suppression et comptage des timers avant/après.
  Les cas de détection supplémentaires vérifient les quatre quadrants, les opacités
  de repos et de pic, l’expansion et l’extinction de l’onde, l’absence de double
  déclenchement, la pause d’un écho actif, le retour à 0 degrés, les retards de
  plusieurs tours et la suppression pendant une onde active.
- `meshcore_typography` et `utf8_nfc` : couverture française et encodage conservés.
- `simulator_sdl` : clics souris et rendu des pages aux trois zooms, phrases
  françaises, pixels du radar différents entre deux phases, 180 images de mesure
  et vérification de la zone d’invalidation. L’horloge est simulée sans attente réelle.
  Un contrôle de pixels sur une couronne autour d’un nœud, excluant son centre
  et son halo, confirme que l’onde est dessinée puis disparaît réellement aux
  trois zooms, à angle de rayon identique entre les comparaisons.

Compilation native réussie, sans nouvel avertissement dans le journal de la
mission. **CTest : 6/6 réussis. ASan/UBSan/LeakSanitizer : 6/6 réussis** dans
`build/sanitizers`, avec cinq exécutables C instrumentés et un contrôle Python
NFC non instrumenté. LeakSanitizer a été exécuté hors sandbox, conformément à
la limitation `ptrace` déjà constatée. Les tests comptent les timers et avancent
l’horloge après destruction pour révéler d’éventuels callbacks invalides.

Pour reproduire la suite native :

```bash
cmake -S . -B build
cmake --build build -j 4
ctest --test-dir build --output-on-failure
```

Pour les sanitizers, reprendre la configuration documentée dans
[PUBLICATION.md](PUBLICATION.md), puis construire les cibles :

```bash
cmake --build build/sanitizers --target test_meshcore_home test_meshcore_navigation test_meshcore_radar test_meshcore_typography test_simulator -j 4
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 \
  ctest --test-dir build/sanitizers --output-on-failure
```

Des rendus de diagnostic ont été générés et inspectés uniquement dans un dossier
temporaire, sans ajout d’image au dépôt. L’option de test `MESHCORE_PREVIEW_DIR`
permet de sauvegarder localement les tampons RGB565 en BMP si un dossier existe ;
ce n’est pas une fonction de l’application ni une dépendance supplémentaire.

## Examen visuel avec F5

1. Ouvrir `simulator.code-workspace` dans VS Code.
2. Sélectionner **Debug LVGL demo with gdb**, puis appuyer sur **F5**.
   La tâche Build compile toujours la cible native et lance `bin/main`.
3. Sur l’Accueil, vérifier `MODE // SIMULATION` et le mouvement lent du rayon.
   Observer au moins un tour de 12 secondes : les cinq positions fixes sont
   presque invisibles au repos, s’illuminent au passage puis émettent une onde
   qui grandit et disparaît. Vérifier aussi l’habillage de dots et les quatre lignes.
4. Passer sur Messages, Contacts, Carte et Réglages. Vérifier Carte au quatrième
   emplacement et Réseau dans Réglages ; aucun réglage matériel n’est activable.
5. Quitter l’Accueil juste après une détection, puis revenir : le balayage et l’écho
   reprennent leur phase, sans rattraper le temps passé ailleurs. Essayer aussi
   des changements rapides et un glissement entre pages.
6. Pour tester un autre zoom, arrêter le débogage, reconfigurer avec
   `cmake -S . -B build -DMESHCORE_SIMULATOR_ZOOM=0.75` (ou `0.5`, `1.0`), reconstruire
   puis relancer F5. La logique reste en 1280 × 720.

La configuration VS Code est inchangée ; F5 n’a pas été réexécuté manuellement
dans cette session. La validation finale sur le bureau et le matériel Tab5 reste
à effectuer. Aucun commit ou push n’est créé pendant les missions 7 et 8 ; les sous-modules,
la branche `main` et les remotes restent inchangés.
