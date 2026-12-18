# Cartographie CORE5 · CORE5 maps

[Français](#français) · [English](#english)

---

## Français

La page **Carte** affiche une carte tactique sombre sur toute la page, derrière
le titre et l'état du module, avec des bords qui se fondent dans le fond.
CORE5 fonctionne **entièrement hors ligne** avec la microSD. En ligne (0.9.43),
le fond par défaut est **OpenStreetMap**, sans clé ; **CARTO** et **Geoapify**
demandent ta propre clé. Internet n'est jamais nécessaire pour utiliser la
carte. La carte dessine aussi les nœuds MeshCore à leur position annoncée et,
depuis la 0.9.41, le chemin d'un message ou la route d'un contact (voir la
[documentation](../DOCUMENTATION.fr.md#carte)). Les tableaux de phases
ci-dessous retracent la construction de la carte.

### État des phases

| Fonction | Phase | Validé |
| --- | --- | --- |
| Fonds de carte multiples, `layer.json`, ancien format BIN | 1 | simulateur |
| PNG, JPEG (baseline), BIN RGB565 | 1 | simulateur |
| Lecture et décodage en tâche de fond, 32 tuiles en mémoire | 1 | simulateur (Tab5 : PSRAM à mesurer) |
| Repli sur un zoom inférieur (jusqu'à 6 niveaux), puis graticule | 1 | simulateur |
| Cache temporaire séparé, expiration, taille maximale | 1 | simulateur |
| Retrait ou insertion de la microSD, tuiles corrompues | 1 | simulateur (Tab5 : détection de carte à brancher) |
| Téléchargement de zone reprenable, quota journalier | 1 (moteur) / 2 (réseau) | simulateur, avec un faux serveur |
| Options › Position et carte › Carte | 1 | simulateur (1280 × 720 et 320 × 480) |
| Saisie, masquage, suppression des clés | 1 | simulateur (mémoire vive) |
| Client HTTPS, téléchargement CARTO et Geoapify, cache, vérification réelle des clés | 2 | voir *Validation de la phase 2* |
| Gestionnaire Wi-Fi, accès Internet, barre d'état | 2 | voir *Validation de la phase 2* |
| Téléchargement de zone Geoapify, préchargement GPS | 2 | voir *Validation de la phase 2* |

### Validation de la phase 2

| Fonction | Testé automatiquement | Simulé | ESP-IDF | Tab5 réelle |
| --- | --- | --- | --- | --- |
| Analyse HTTP, classement des réponses, temporisation, masquage des clés | oui (`meshcore_fetch`) | — | code commun | à revoir sur le terrain |
| Transport HTTPS OpenSSL (chaîne, nom d'hôte, délai, annulation, 401/403/429/503, découpage) | oui, contre des serveurs TLS locaux (`http_openssl`) | — | — | — |
| Tuiles CARTO et Geoapify réelles dans le simulateur | **non dans ce dépôt** : mon environnement n'a pas accès à Internet | — | — | à faire sur ton ordinateur (`core5_map_probe`, `MESHCORE_MAP_DEBUG=1`) |
| Chaîne complète sans microSD : réponse valide → pixels à l'écran, déplacement, zoom, changement de fournisseur, sans GPS, textes d'état, diagnostic sans clé | oui (`map_pipeline`, faux fournisseurs PNG palette et RVB, tampon d'image relu) | serveurs scriptés | code commun | à faire |
| Téléchargeur : 2 requêtes, annulation, pauses, quota, filigrane CARTO, `no-store`, `max-age`, carte pleine | oui (faux serveur, ASan/UBSan et TSan) | serveur scripté | code commun | à mesurer |
| Carte : tuiles téléchargées puis affichées, hors ligne depuis le cache, clé refusée | oui (`meshcore_map`) | serveur scripté | — | à faire |
| Zone Geoapify permanente, pause, reprise après redémarrage | oui (`meshcore_fetch`, `meshcore_map`) | serveur scripté | code commun | à faire |
| Gestionnaire Wi-Fi (mots de passe, reconnexion, perte, Internet) | oui (`meshcore_wifi`, `meshcore_settings`) | réseaux fictifs | — | à faire |
| Sonde Internet | oui (transport scripté) | — | code commun | à faire |
| `meshcore_http_esp.c`, `meshcore_wifi_esp.c`, `meshcore_keys_nvs.c` | — | — | **écrits, non compilés** (pas de cible ESP-IDF ici) | à compiler et valider |
| Préchargement GPS | non (aucun GPS encore) | — | — | avec le M003-V21 |

### Cartographie connectée

**Simulateur** :
- Construit avec OpenSSL (présent sur ta machine), le simulateur utilise
  **ta vraie connexion Internet** et le magasin de certificats du système.
- `MESHCORE_NET=test` rend les réponses de test (sans Internet).
- Le Wi-Fi est simulé : quatre réseaux fictifs, mot de passe de démo
  `core5-demo`. « Core5-Atelier » est mémorisé au démarrage, donc le
  simulateur s'y connecte tout seul. L'accès à Internet, lui, est vérifié
  pour de vrai.
- Pour voir une vraie carte : Options › Position et carte › Carte › RÉGLER › CLÉS API, saisir la clé
  CARTO ou Geoapify, choisir le fond, puis ouvrir la page Carte.
- Une clé CARTO limitée à certains sites web renvoie 403 (« Accès
  restreint ») : crée une clé sans restriction de site.

**Téléchargeur** (`src/app/meshcore_tile_fetch.c`) :
- Au plus **2 requêtes simultanées**. Les zones et le préchargement passent
  dans les mêmes deux files, après les tuiles de l'écran.
- Une tuile qui sort de l'écran est retirée de la file, ou annulée en cours
  de route.
- Réponses :
  - 401 : clé refusée ; 403 : accès restreint. Le fournisseur s'arrête
    jusqu'à la saisie d'une nouvelle clé.
  - 429 : quota atteint, pause d'au moins 60 s ou selon `Retry-After`.
  - 5xx, délai dépassé, TLS ou réseau : pause de 1, 2, 4… jusqu'à 60 s.
- Geoapify : compteur journalier local, arrêt à 90 % des 3 000 crédits.
- Chaque fichier reçu est **décodé avant d'entrer dans le cache**.
- `Cache-Control: no-store` est respecté. Un `max-age` plus court que
  30 jours raccourcit la vie d'une tuile CARTO. Pour Geoapify, sa politique
  publiée autorise la conservation.
- Le cache est réduit à sa taille maximale toutes les 200 tuiles.
- **Filigrane CARTO** : une clé inconnue reçoit une tuile « API KEY
  REQUIRED » avec un HTTP 200. VÉRIFIER compare la tuile 2/2/1 avec la clé
  et la même tuile sans clé : identiques, la clé est refusée. Ce filigrane
  n'entre ensuite jamais dans le cache.
- Les tuiles qui ont échoué sont redemandées toutes les 15 s tant
  qu'Internet est là.
- Perte d'Internet : l'indicateur passe à CACHE ou HORS LIGNE. Le cache et
  les cartes permanentes restent affichés ; le GPS et MeshCore ne dépendent
  pas du réseau.

**Wi-Fi** (`src/app/meshcore_wifi.c`, Options › Wi-Fi) :
- Interrupteur, recherche des réseaux (les plus forts en premier),
  connexion aux réseaux ouverts et WPA2 (8 à 63 caractères).
- Mot de passe saisi au clavier CORE5 (ou collé), masqué, avec l’œil à droite du champ.
- Réseaux mémorisés : en mémoire vive dans le simulateur ; partition
  chiffrée `core5_keys` sur la Tab5, où le stockage Wi-Fi propre à ESP-IDF
  est désactivé.
- Reconnexion automatique (10 s puis jusqu'à 120 s), jamais après un
  DÉCONNECTER volontaire.
- **Accès Internet vérifié à part** : une requête vers `/` des serveurs
  CARTO puis Geoapify, sans clé. Toute réponse HTTP prouve l'accès ; un
  échec DNS, TCP ou TLS sur les deux signale l'absence d'accès (portail
  captif par exemple). Contrôle toutes les 60 s, ou 15 s tant que l'accès
  manque.
- La barre d'état affiche le vrai Wi-Fi. Les téléchargements suivent
  l'accès à Internet, pas seulement la connexion Wi-Fi.

**Zones et préchargement (Geoapify seulement)** :
- TÉLÉCHARGER LA ZONE prend un disque autour du centre de la carte, avec le
  rayon (5, 10, 25 ou 50 km) et les zooms choisis.
- Seules les tuiles manquantes sont demandées. La zone est gardée dans
  `core5/maps/geoapify/<style>`, avec un `layer.json`.
- Barre de progression, PAUSE, REPRENDRE et ANNULER. La progression est
  enregistrée à chaque pas et revient en pause après un redémarrage.
- Refusé si la place estimée dépasse l'espace libre moins une réserve de
  32 Mio.
- Le préchargement automatique (désactivé par défaut) ne part que d'une
  **position GPS**, jamais d'une position par défaut. Il ne recommence
  qu'après un déplacement de la moitié du rayon, et va dans le cache.
- CARTO n'autorise ni l'un ni l'autre : les commandes sont grisées, avec la
  raison.

### Panne « clés valides, carte vide » (corrigée)

Constat sur le ThinkPad : clés CARTO et Geoapify vérifiées valides, mais aucune
tuile affichée. La vérification d'une clé ne passe pas par la chaîne des
tuiles ; elle ne prouvait donc pas que cette chaîne fonctionnait.

**Causes**, communes aux deux fournisseurs :

1. Sans microSD (le simulateur lancé sans dossier `sdcard`, qui n'est pas
   dans le dépôt), le fond en ligne n'a pas de dossier de cache. Le
   téléchargeur refusait alors toute demande de tuile
   (`meshcore_fetcher_request`) : rien n'était jamais téléchargé.
2. Même avec un téléchargement, une tuile n'atteignait l'écran **qu'en
   passant par le cache de la microSD**. Sans carte, ou carte pleine,
   ou en-tête `no-store`, la tuile décodée était jetée.
3. Une tuile arrivée pendant la lecture d'une case (souvent remplie par le
   zoom inférieur agrandi) pouvait rester agrandie au lieu d'être relue.

**Correction**, sans changer de moteur ni de fournisseur :

- les tuiles téléchargées sont gardées **en mémoire vive** (6 Mio au plus,
  192 tuiles, les moins récemment lues partent d'abord ; PSRAM sur la Tab5),
  puis, s'il y a une carte, aussi dans son cache ;
- le lecteur de tuiles cherche : carte permanente → cache microSD → mémoire
  vive → téléchargement → zoom inférieur agrandi → quadrillage ;
- la demande d'une tuile n'exige plus de microSD ;
- une tuile invalidée pendant sa lecture est relue ;
- à la fin d'une pause du fournisseur (503, 429), les tuiles manquantes
  sont redemandées aussitôt.

Rien n'est écrit hors de la microSD ; la mémoire vive est oubliée à la
fermeture, ce qui respecte les conditions de CARTO (30 jours au plus) et la
règle `no-store` (affichage seulement, jamais de copie sur la carte).

### Ce que dit la carte quand elle est vide

Jamais de carte vide sans explication, en une ligne discrète en bas à droite :

| Situation | Texte |
| --- | --- |
| Tuiles en cours de téléchargement | « <fond> • téléchargement des tuiles… » |
| Lecture en cours sans réseau | « Chargement de la carte… » |
| Pas d'accès Internet | « Connexion indisponible • aucune carte locale » |
| Erreur du fournisseur | « <fond> : HTTP 503 » (le détail réel) |
| Pause du fournisseur | « Geoapify en pause 8 s : HTTP 429 » |
| Clé absente, invalide, restreinte, quota | « <fond> : clé API absente (Options › Position et carte › Carte) »… |
| Tuiles illisibles | « <fond> : erreur de décodage des tuiles » |
| Hors ligne strict | « Hors ligne strict • aucune carte locale » |
| Fond local sans carte | « microSD absente • aucune carte locale » |

Dès qu'une tuile est affichée, l'attribution du fond reprend sa place.

### Diagnostic de la carte

Dans le simulateur, depuis la racine du dépôt (fish, bash ou zsh) :

```fish
env MESHCORE_MAP_DEBUG=1 ./bin/main
```

Chaque étape s'écrit dans le terminal, une ligne par événement :

- `carte` : fond choisi (fournisseur, style), clé transmise **oui/non**,
  accès Internet et transport ;
- `réseau` : requête n° (fournisseur, style, z/x/y), réponse (code HTTP, type
  MIME, octets, nature de l'image : « PNG 256×256 palette 8 bits »…), pauses,
  tuiles non demandées et pourquoi ;
- `tuiles` : décodage, tuile prête pour le rendu et sa source (mémoire,
  microSD, zoom inférieur), quadrillage ;
- `cache` : lectures et écritures de la microSD, mémoire vive ;
- `rendu` : centre, zoom, plage x/y, tuiles demandées, **affichées** (et
  d'où), en attente, en quadrillage ; tuile reçue → redessin.

**Jamais une clé**, même partielle : ni dans les lignes, ni dans une URL, ni
dans le corps d'une réponse (une page d'erreur n'est jamais recopiée).

Pour garder une trace : `env MESHCORE_MAP_DEBUG=1 ./bin/main 2> carte.log`.

#### Sonde autonome avec tes vraies clés

`bin/core5_map_probe` vérifie une vraie tuile (Paris, zoom 12) étape par étape,
avec le même code que le simulateur :

```fish
./bin/core5_map_probe carto
./bin/core5_map_probe geoapify
./bin/core5_map_probe geoapify dark-matter --save
```

La clé est demandée **sans écho** (ou lue sur l'entrée standard, par exemple
depuis un gestionnaire de mots de passe), jamais en argument : elle ne va ni
dans l'historique de fish, ni dans la liste des processus, ni à l'écran.
Étapes : requête HTTPS (code, type, taille, durée), contenu (PNG, dimensions),
décodage (couleurs), pour CARTO la même tuile sans clé (filigrane), puis la
chaîne CORE5 sans microSD. `--save` écrit l'image dans
`/tmp/core5-probe-<fournisseur>.png`. Code de sortie 0 si tout est bon.

### Ce que l'on voit

- **Tuiles** du fond choisi. Une tuile absente est remplacée par la tuile d'un
  zoom inférieur du **même** fond, agrandie. Faute de mieux, le **graticule**
  (latitudes et longitudes) reste seul. Le graticule est toujours tracé
  au-dessus des tuiles, comme sur une carte militaire.
- **Aucun viseur permanent** au centre. Le **viseur tactique** n'apparaît que
  lorsqu'une position est connue (voir *Position, viseur et coordonnées*).
- **Échelle** (1, 2 ou 5 × 10ⁿ m).
- **Séquence d'acquisition** pendant que les tuiles arrivent, quand plus de
  la moitié de la vue manque (et après un changement de fond) : réticule qui
  chasse puis se verrouille (« VERROUILLÉ »), lignes de statut tapées (fond,
  liaison, tuiles reçues avec barre segmentée, secteur), balayage et
  parasites. Elle reste au moins 0,9 s. Sans tuile reçue :
  « ACQUISITION IMPOSSIBLE ». Hors ligne sans microSD, rien ne peut arriver :
  pas de séquence, la note dit pourquoi.
- **Ligne d'état** :
  - l'indicateur, **HORS LIGNE**, **CACHE** (tuiles du cache affichées),
    **EN LIGNE** (phase 2) ou **HORS LIGNE STRICT** ;
  - les coordonnées du centre ;
  - le zoom, de 2 à 19.
- **Attribution** du fond, toujours visible tant que ses tuiles sont affichées.
  Elle n'est jamais tronquée. Le « © » s'affiche « (c) » tant que la police ne
  contient pas ce glyphe.
- **Commandes** : glisser pour déplacer ; **+ / −** ou double toucher pour
  zoomer ; un toucher recentre (voir ci-dessous) ; un appui long donne
  les coordonnées du lieu ; ⌖ revient sur ta position (sinon au centre de
  départ).

Le centre de départ est la **capitale du pays de la langue de l'interface**
(Paris en français), en attendant le GPS M003-V21 ou une position saisie.
**Une position par défaut n'est jamais annoncée sur le réseau.**

### Position, viseur et coordonnées

**D'où vient ta position** (`meshcore_map_position()`), par priorité :

1. **GPS** : une position reçue du module, tant que **Options › Position et carte ›
   GPS** est activé (activé par défaut). Sa première position
   recentre la carte ; les suivantes déplacent le viseur sans bouger la vue.
2. Sinon la **plus récente** de :
   - la **position fixe** saisie ou collée dans Options (coordonnées) ;
   - la **position pointée** : un toucher sur la carte (session seulement).

Tant qu'aucune n'existe, **il n'y a pas de viseur**. Ta position reste sur
l'appareil : **rien n'est envoyé sur le réseau maillé** (la compatibilité
MeshCore est inchangée).

**Sur la carte** :
- **Toucher** : CORE5 attend 0,35 s (un second toucher serait un double
  toucher, qui zoome), puis la carte **glisse** jusqu'au point. Sans
  position GPS, ce point devient ta **position pointée** et le viseur s'y
  **verrouille**. Avec une position GPS, le toucher recentre seulement.
  Un glissement n'est jamais pris pour un toucher (12 px de tolérance).
- **Viseur tactique** (`src/ui/meshcore_map_reticle.c`) : quatre crochets
  arrivent de loin en tournant pendant qu'un anneau pointillé se referme et
  que de longs traits convergent ; claquement (éclair, onde, rebond) ; puis
  une plaque tape la source (POSITION GPS en vert, POSITION FIXE, POSITION
  POINTÉE) et les coordonnées.
  Ensuite il reste fixe avec une pulsation lente toutes les 2,6 s. Seule la
  petite zone autour du viseur est redessinée, pendant le verrouillage et
  les pulsations. Sur 320 × 480, la plaque passe sous le viseur si la place
  manque à droite et à gauche.
- **Appui long** (0,4 s, doigt immobile) : un carré marque le point et une
  fiche s'ouvre avec ses coordonnées WGS84, par exemple
  `44.49850 N, 0.16600 E` (5 décimales, environ 1 m). **COPIER** les met
  dans le presse-papiers, prêtes à coller dans la position fixe des Options ;
  **POSITIONNER ICI** en fait ta position pointée (masqué quand le GPS a la
  main). Aucune connexion, aucun service extérieur. La fiche se ferme par ✕,
  Échap, un toucher à côté ou un changement d'onglet.

**Options › Position et carte › GPS** :
- **GPS** : interrupteur. La note dit si une position est reçue.
- **Position fixe** : **SAISIR / MODIFIER** ouvre l'éditeur (champ non
  sensible : copier-coller libre, Ctrl+V ou icône de collage). Accepté
  (`meshcore_geo_parse()`), latitude d'abord sauf si les lettres disent le
  contraire : `44.49850 N, 0.16600 E` (ce que copie l'appui long),
  `44.4985, 0.166`, `44.4985 0.166`, `44,4985; 0,166`, `44,4985 0,166`,
  `N 44.4985 E 0.166`, `33.5 S 70.25 W` (S, W ou O pour le sud et
  l'ouest), avec ou sans `°`. Des coordonnées illisibles s'affichent dans
  l'éditeur, qui reste ouvert. **EFFACER** retire la position fixe.

### Fournisseurs et conditions

Conditions vérifiées en décembre 2026. Relis-les avant chaque mise en service.

**CARTO Dark Matter** (`carto/dark_all`), en ligne uniquement :
- **Clé personnelle** obligatoire, la tienne et non celle d'un autre.
- Usage non commercial gratuit jusqu'à 5 millions de requêtes par mois
  (1 million en commercial).
- **Cache sur l'appareil limité à 30 jours**, et supprimé si tu cesses
  d'utiliser le service.
- **Aucun téléchargement massif**, aucun préchargement, aucun stockage
  permanent : CORE5 désactive ces fonctions pour CARTO.
- Attribution : « © OpenStreetMap contributors © CARTO ».
- Sans horloge de confiance, CORE5 n'affiche pas les tuiles CARTO en cache
  (voir *Horloge* plus bas).

**Geoapify**, en ligne et hors ligne :
- Styles proposés : `dark-matter`, `dark-matter-purple-roads` (« violet ») et
  `dark-matter-dark-grey` (« gris »). Geoapify n'a **aucun style topo ou
  relief** : pour du relief, importe un fond personnalisé.
- Tuiles PNG de 256 px, zooms 0 à 20 côté serveur ; CORE5 s'arrête au zoom 19.
- **Stockage permanent** : Geoapify annonce une « open tile policy »
  (tuiles à mettre en cache, stocker et redistribuer). Cette règle figure sur
  la page produit et dans la FAQ, pas dans les CGU (v5 du 2 février 2024).
  Les CGU ne l'interdisent pas.
- **Téléchargement de zone et préchargement** : non interdits. Les CGU
  défendent toute charge « déraisonnable » (appréciée par Geoapify) et la
  répartition des requêtes sur plusieurs comptes. CORE5 ne télécharge donc
  que les tuiles manquantes, avec 2 requêtes simultanées et un quota local.
- **Offre gratuite** :
  - 3 000 crédits par jour et 5 requêtes par seconde (limite ×4 pour les
    tuiles) ;
  - une tuile coûte 0,25 crédit, soit **environ 12 000 tuiles par jour** ;
  - les limites sont « souples » : Geoapify écrit d'abord, puis peut bloquer
    un compte qui dépasse sans cesse ;
  - CORE5 s'arrête à **90 % du quota** et reprend le lendemain (jour UTC,
    horloge de confiance requise).
- Attribution : « Powered by Geoapify » (obligatoire en offre gratuite)
  • « © OpenMapTiles » • « © OpenStreetMap contributors ».

**OpenStreetMap** (`osm/sombre`, `osm/standard`, depuis la 0.9.4), en ligne
uniquement, **sans clé** : le fond par défaut quand aucune clé n'est saisie,
pour que la carte marche dès le premier démarrage. Décidé avec Pierre le
12 décembre 2026 (la règle était « CARTO et Geoapify seulement »).
- Tuiles du serveur de l'OSMF (`https://tile.openstreetmap.org/{z}/{x}/{y}.png`),
  en HTTPS seulement, avec l'identifiant propre de CORE5 (`User-Agent`).
- `osm/sombre` : les mêmes tuiles, assombries sur la Tab5 au décodage
  (l'OSMF ne sert pas de style sombre) ; `osm/standard` : telles quelles.
- **Aucun téléchargement de zone ni préchargement** : la politique des
  tuiles de l'OSMF interdit le hors-ligne et le téléchargement en masse ;
  CORE5 désactive ces fonctions pour OpenStreetMap.
- Cache : les en-têtes de cache du serveur sont suivis (au moins 7 jours
  demandés quand ils manquent), 30 jours au plus sur la microSD.
- Attribution visible sur la carte : « © OpenStreetMap contributors ».
- Service gratuit, sans garantie : l'OSMF peut couper un usage qui pèse
  trop. Pour un parc important de Tab5, prévoir un fournisseur payant.

Aucun autre fournisseur de tuiles n'est intégré au firmware. Ne télécharge
jamais en masse depuis un serveur qui l'interdit (tile.openstreetmap.org,
CARTO…).

**Position approximative par Internet** (pas un fond de carte) : Geoapify IP
Geolocation avec la clé Geoapify (un crédit par démarrage), sinon FreeIPAPI
(`https://free.freeipapi.com/api/v1/json`, gratuit, sans clé, usage
commercial permis, 60 requêtes par minute). L'adresse Internet de la Tab5
leur est envoyée une fois par démarrage ; la position reste sur la carte,
jamais sur le réseau maillé. Interrupteur : Options › Position et carte › GPS.

Sources :
- CARTO, conditions : https://carto.com/legal (Basemaps, §8, §9.c, §13)
- Geoapify :
  - CGU : https://www.geoapify.com/terms-and-conditions/
  - Tarifs : https://www.geoapify.com/pricing/ et https://www.geoapify.com/pricing-details/
  - Politique des tuiles : https://www.geoapify.com/map-tiles/
  - Documentation : https://apidocs.geoapify.com/docs/maps/map-tiles/
- OpenStreetMap, politique des tuiles : https://operations.osmfoundation.org/policies/tiles/
- FreeIPAPI : https://freeipapi.com/ (et /llms.txt, /terms)

### Clés API

Dans **Options › Position et carte › Carte › RÉGLER › CLÉS API** (créer une clé : [CARTO](https://www.carto.com/basemaps/apikey/), [Geoapify](https://myprojects.geoapify.com/register)), pour CARTO et pour Geoapify :

- **SAISIR** puis **MODIFIER** ouvrent un éditeur au clavier CORE5. Le
  champ est masqué ; l’œil à droite du champ le montre pendant la frappe.
  La clé peut être collée (Ctrl+V ou icône de collage), jamais copiée. Une
  nouvelle clé se tape en entier : le champ n'est jamais prérempli.
- **Format accepté** : 16 à 256 caractères,
  lettres, chiffres, point, tiret et soulignement. Les espaces autour sont
  retirés.
- Une clé enregistrée n'apparaît que par ses **quatre derniers caractères**
  (« •••• 4f2c »). **AFFICHER** la montre en entier pendant 10 secondes,
  puis elle se masque toute seule ; fermer la fenêtre la masque aussi.
- **SUPPRIMER** demande **CONFIRMER** (4 secondes), puis efface la clé de la
  mémoire et du stockage.
- Le mode hors ligne **n'a jamais besoin de clé**.

**États** (`src/app/meshcore_keys.h`) :

| État | Sens |
| --- | --- |
| Absente | aucune clé |
| Renseignée • non vérifiée | saisie, ou relue au démarrage, jamais confirmée par le fournisseur |
| Vérification… | une requête de contrôle est en cours |
| Valide | **le fournisseur a accepté la clé** |
| Invalide | le fournisseur l'a refusée (401), ou CARTO l'a traitée comme absente (filigrane) |
| Accès restreint | clé connue mais limitée, par exemple à certains sites web (403) |
| Quota atteint | acceptée mais au-delà de son quota (429) |
| Service indisponible | pas de réponse : hors connexion, erreur serveur, délai dépassé |

Une clé n'est **jamais affichée valide sans réponse du fournisseur**.
Modifier une clé efface le verdict précédent. Une réponse qui arrive pour
une clé changée entre-temps est ignorée. En hors ligne strict, aucune
vérification n'est possible.

**Simulateur** :
- Les clés restent **en mémoire vive uniquement** : rien n'est écrit sur
  disque ni dans les journaux. Elles sont **oubliées à la fermeture du
  simulateur**, et l'écran le dit.
- Avec OpenSSL, VÉRIFIER envoie une **vraie requête** au fournisseur (voir
  *Cartographie connectée*). En mode test (`MESHCORE_NET=test`, ou sans
  OpenSSL), un **double de test** répond après 0,7 s la « Réponse de test »
  choisie (ACCEPTÉE, REFUSÉE, QUOTA, INDISPONIBLE). L'état l'affiche alors
  avec la mention **« (test simulé) »**.
- Les tests vérifient qu'aucune clé n'apparaît ni sur la microSD simulée ni
  dans le journal LVGL.

**Tab5** (`src/platform/esp32/meshcore_keys_nvs.c`, **à valider sur le
matériel**, rien n'est compilé ici) :
- partition NVS dédiée `core5_keys`, chiffrée avec le schéma HMAC
  d'ESP-IDF. Les clés XTS de la NVS dérivent d'un secret gravé en eFuse,
  illisible par le logiciel : une copie de la flash ne suffit pas ;
- réglages : `CONFIG_NVS_SEC_KEY_PROTECT_USING_HMAC=y`,
  `CONFIG_NVS_SEC_HMAC_EFUSE_KEY_ID` (bloc 0 à 5, -1 par défaut à changer),
  et `CONFIG_NVS_ENCRYPTION=y` pour chiffrer aussi la NVS par défaut, qui
  contient les identifiants Wi-Fi ;
- pour un appareil qui quitte tes mains : **chiffrement de la flash** (mode
  release) et **démarrage sécurisé**. Sans eux, un firmware non signé
  pourrait demander les mêmes clés au périphérique HMAC ;
- les journaux ne citent jamais une clé : seulement le nom de l'erreur
  ESP-IDF. Si la partition ou le secret HMAC manque, les clés restent en
  mémoire vive et l'écran l'indique ;
- la vérification demande la tuile 2/2/1 avec la clé et note la réponse :
  200 valide, 401 invalide, 403 accès restreint, 429 quota, pas de réponse
  indisponible ; pour CARTO, la comparaison au filigrane s'ajoute.

**Risque résiduel** : LVGL libère sans les effacer certains tampons de
texte du champ, par exemple au passage du mode masqué au mode visible. CORE5
efface ceux qu'il contrôle, à l'enregistrement, à l'annulation, à la
fermeture et à la destruction.

### Organisation de la microSD

```
/core5/maps/geoapify/<style>/<z>/<x>/<y>.png   tuiles Geoapify permanentes
/core5/maps/geoapify/<style>/layer.json
/core5/maps/custom/<nom>/<z>/<x>/<y>.<png|jpg|bin>   tes cartes
/core5/maps/custom/<nom>/layer.json
/core5/maps/<z>/<x>/<y>.bin                    premier format CORE5 (toujours lu)
/core5/cache/carto/dark_all/<z>/<x>/<y>.png    cache temporaire CARTO (30 jours max)
/core5/cache/geoapify/<style>/<z>/<x>/<y>.png  cache temporaire Geoapify
/core5/cache/clock.txt                         dernière heure de confiance
/core5/cache/geoapify/quota.txt                crédits consommés aujourd'hui
/core5/maps/.download                          progression d'un téléchargement
```

Points communs :
- Tuiles de 256 × 256, projection **EPSG:3857** (Web Mercator), numérotation
  **XYZ** (y compté depuis le nord).
- Le **cache** est isolé par fournisseur et par style. VIDER LE CACHE
  n'efface que `core5/cache`.
- Les **cartes permanentes** (`core5/maps`) ne sont jamais effacées
  automatiquement. Une tuile permanente illisible est ignorée, jamais
  supprimée. Une copie en cache illisible est supprimée (elle reviendra du
  serveur).
- Toute écriture passe par `<fichier>.part`, vidé sur la carte puis renommé :
  une coupure ne laisse jamais de tuile à moitié écrite. Les `.part`
  orphelins sont supprimés au nettoyage du cache.

**layer.json** (obligatoire pour toute carte permanente) :

```json
{
  "name": "Relief Gascogne",
  "provider": "custom",
  "format": "png",
  "projection": "EPSG:3857",
  "minzoom": 8,
  "maxzoom": 15,
  "bounds": [-1.5, 43.8, 1.2, 45.2],
  "attribution": "© OpenStreetMap contributors",
  "license": "ODbL 1.0"
}
```

Règles de lecture :
- **Champs requis** : `format` (`png`, `jpg`/`jpeg` ou `bin`), `projection`
  (`EPSG:3857`), `minzoom`, `maxzoom`, `attribution`.
- **Champs facultatifs** : `name`, `bounds` (ouest, sud, est, nord en
  degrés), `license`, `style`, `scheme` (seul `xyz` est accepté).
- Un fichier refusé apparaît, grisé, dans Options › Position et carte › Carte avec la raison
  (« layer.json absent », « projection autre que EPSG:3857 »…).

**Ordre de recherche d'une tuile** (jamais d'emprunt à un autre fond) :

1. dossier permanent du fond choisi ;
2. cache du même fond, s'il est encore valable ;
3. téléchargement (phase 2) ;
4. tuile d'un zoom inférieur du même fond, recadrée et agrandie (bilinéaire),
   jusqu'à 6 niveaux : c'est aussi l'aspect au-delà du zoom maximal d'une
   carte ;
5. graticule.

### Formats

| Format | Lecture | Remarques |
| --- | --- | --- |
| PNG | décodeur CORE5 sans allocation | gris, RGB, palette, gris + alpha, RGBA ; 1 à 16 bits ; transparence posée sur le fond `#06060B`. **Pas d'entrelacement** (Adam7) : `core5_pack.py` le retire. |
| JPEG | TJpgDec (LVGL) | **baseline** seulement : `core5_pack.py` réencode les JPEG progressifs. |
| BIN | direct | RGB565 petit-boutiste, brut (131 072 octets) ou après un en-tête de 12 octets `"C5T1" \| largeur u16 LE \| hauteur u16 LE \| format u8 = 1 \| 3 × 0`. |

Le format est reconnu au contenu. Un fichier tronqué, au CRC faux ou d'une
autre taille que 256 × 256 est refusé : rien d'abîmé n'arrive à l'écran.

### Horloge et expiration du cache

L'âge d'une tuile en cache est la date de son fichier, écrite au moment du
téléchargement, toujours avec une horloge de confiance. Pour juger un âge
après un redémarrage, CORE5 prend, dans l'ordre :

1. l'heure reçue depuis le démarrage (NTP par le Wi-Fi, GPS) ;
2. l'horloge temps réel, si elle est plausible : pas avant la compilation
   du firmware, ni avant la dernière heure de confiance ;
3. sinon une **borne basse** : dernière heure de confiance enregistrée
   (`core5/cache/clock.txt`, mise à jour toutes les heures) plus le temps
   écoulé depuis le démarrage.

Une tuile plus vieille que la limite selon la borne basse l'est forcément :
elle est supprimée. Avec la seule borne basse, les tuiles **CARTO** ne sont
pas affichées, faute de pouvoir prouver qu'elles ont moins de 30 jours. Les
tuiles Geoapify le restent.

### Zooms, échelles et volumes

| Zoom | Usage |
| --- | --- |
| 2–5 | Monde et continents |
| 6–8 | Pays |
| 9–11 | Déplacements régionaux |
| 12–13 | Villes |
| 14–15 | Routes et chemins |
| 16–17 | Randonnée et navigation précise |
| 18–19 | Bâtiments |

Pour une grande zone, privilégie les **zooms 8 à 14** : chaque zoom en plus
multiplie le nombre de tuiles par quatre.

L'échelle **dépend de la latitude** (Web Mercator) : un pixel couvre
156 543 m × cos(latitude) / 2^zoom.

| Zoom | Équateur | 45° (Marmande) | 60° (Oslo) |
| --- | --- | --- | --- |
| 8 | 611 m/px | 432 m/px | 306 m/px |
| 10 | 153 m/px | 108 m/px | 76 m/px |
| 12 | 38 m/px | 27 m/px | 19 m/px |
| 14 | 9,6 m/px | 6,8 m/px | 4,8 m/px |
| 16 | 2,4 m/px | 1,7 m/px | 1,2 m/px |
| 17 | 1,2 m/px | 0,84 m/px | 0,60 m/px |
| 19 | 0,30 m/px | 0,21 m/px | 0,15 m/px |

**Estimations** (disque autour de Marmande, carré englobant téléchargé ;
environ 14 Kio par tuile sombre, valeur à confirmer sur de vraies tuiles
Geoapify en phase 2 ; quota de 12 000 tuiles par jour) :

| Zone | Zooms | Tuiles | Taille | Quota gratuit |
| --- | --- | --- | --- | --- |
| rayon 10 km | 8–14 | 199 | 2,7 Mio | 2 % d'une journée |
| rayon 10 km | 8–16 | 2 913 | 40 Mio | 24 % |
| rayon 25 km | 8–14 | 1 263 | 17 Mio | 11 % |
| rayon 25 km | 8–16 | 18 200 | 250 Mio | 1,5 jour |
| rayon 50 km | 8–14 | 4 664 | 64 Mio | 39 % |
| rayon 50 km | 8–16 | 71 479 | 980 Mio | 6 jours |
| France entière | 2–12 | 36 510 | 0,5 Gio | 3 jours |
| France entière | 2–14 | 575 655 | 7,7 Gio | 48 jours |

Options › Position et carte › Carte affiche l'estimation de la zone choisie avant tout
téléchargement.

### Préparer une carte sur ton ordinateur

1. **Obtenir des tuiles raster dont la licence permet l'usage hors ligne** :
   - une carte que tu génères toi-même à partir des données OpenStreetMap
     (ODbL : attribution « © OpenStreetMap contributors ») ;
   - un export QGIS (« Générer des tuiles XYZ », en MBTiles ou en dossier) ;
   - des tuiles Geoapify téléchargées avec ta clé.
2. **Les ranger pour CORE5** avec `tools/maps/core5_pack.py`, qui :
   - lit un MBTiles raster ou un dossier `z/x/y` (`--tms` pour les dossiers
     TMS) ;
   - vérifie chaque tuile ;
   - corrige les PNG entrelacés et les JPEG progressifs ;
   - écrit `layer.json`.

   ```
   python3 tools/maps/core5_pack.py region.mbtiles /media/SD \
       --name relief-gascogne --title "Relief Gascogne" \
       --attribution "© OpenStreetMap contributors" --license "ODbL 1.0"
   ```

   Ajoute `--format bin` pour le premier format CORE5, ou
   `--minzoom` / `--maxzoom` pour limiter les zooms.
3. **Copier** `core5/` à la racine de la microSD.
4. Dans **Options › Position et carte › Carte**, choisir le fond. Insérée ou retirée, la carte
   est relue toute seule.

Le **Core5 Map Manager** (application de bureau, plus tard) fera tout cela
en un écran : choisir la région, le fond et les zooms, voir l'estimation,
préparer les tuiles, importer MBTiles ou PMTiles raster, exporter vers la
microSD. Il n'est pas nécessaire au moteur : le firmware n'embarque ni SQLite
ni moteur vectoriel.

`tools/maps/tile_codec.py` convertit une image de 256 × 256 en `.bin` et
inversement (`--selftest`).

### Simulateur

- La microSD est un dossier : `MESHCORE_SD`, sinon `./sdcard`.
- Supprimer ou renommer ce dossier revient à retirer la carte : la page Carte
  s'en aperçoit en une seconde.
- Les tests (`ctest`) couvrent sans réseau :
  - les tuiles manquantes, corrompues ou expirées ;
  - le retrait de la carte et la carte pleine ;
  - le changement de fond et le déplacement rapide (requêtes annulées) ;
  - le redémarrage pendant un téléchargement ;
  - la perte de connexion, le quota atteint et la clé refusée (faux serveur) ;
  - la navigation sans aucune connexion ;
  - la chaîne complète **sans microSD**, jusqu'aux pixels (`map_pipeline`).
- À valider sur la **Tab5 réelle** : débit et chauffe de la microSD, mémoire
  PSRAM (32 × 128 Kio + environ 1 Mio de tampons), pile du fil de lecture
  (16 Kio conseillés, `esp_pthread_set_cfg`), détection d'insertion de la
  carte, pincement à deux doigts, et toute la phase 2.

---

## English

The **Map** page shows a dark tactical map over the whole page, behind the
title and module state, with edges fading into the background. CORE5 works
**fully offline** with the microSD card. Online (0.9.43), the default basemap
is **OpenStreetMap**, without a key; **CARTO** and **Geoapify** need your own
key. Internet is never needed to use the map. The map also draws the MeshCore
nodes at their advertised position and, since 0.9.41, a message's path or a
contact's route (see the [documentation](../DOCUMENTATION.md#map)). The phase
tables below trace how the map was built.

### Phase status

| Feature | Phase | Validated |
| --- | --- | --- |
| Several basemaps, `layer.json`, legacy BIN tree | 1 | simulator |
| PNG, JPEG (baseline), BIN RGB565 | 1 | simulator |
| Background reading and decoding, 32 tiles in memory | 1 | simulator (Tab5: PSRAM to measure) |
| Lower-zoom fallback (up to 6 levels), then graticule | 1 | simulator |
| Separate temporary cache, expiry, size budget | 1 | simulator |
| Card removal or insertion, corrupt tiles | 1 | simulator (Tab5: card detect to wire) |
| Resumable area download, daily quota | 1 (engine) / 2 (network) | simulator, fake server |
| Options › Position and map › Map | 1 | simulator (1280 × 720 and 320 × 480) |
| Key entry, masking, deletion | 1 | simulator (RAM) |
| HTTPS client, CARTO and Geoapify downloads, cache, real key checks | 2 | see *Phase 2 validation* |
| Wi-Fi manager, Internet access, status bar | 2 | see *Phase 2 validation* |
| Geoapify area download, GPS prefetch | 2 | see *Phase 2 validation* |

### Phase 2 validation

| Feature | Automated tests | Simulated | ESP-IDF | Real Tab5 |
| --- | --- | --- | --- | --- |
| HTTP parsing, verdicts, backoff, key masking | yes (`meshcore_fetch`) | — | shared code | to review in the field |
| OpenSSL HTTPS transport (chain, host name, deadline, cancel, 401/403/429/503, truncation) | yes, against local TLS servers (`http_openssl`) | — | — | — |
| Real CARTO and Geoapify tiles in the simulator | **not in this repository**: my environment has no Internet | — | — | to do on your computer |
| Downloader: 2 requests, cancel, pauses, quota, CARTO watermark, `no-store`, `max-age`, full card | yes (fake server, ASan/UBSan and TSan) | scripted server | shared code | to measure |
| Map: tiles downloaded then drawn, offline from cache, refused key | yes (`meshcore_map`) | scripted server | — | to do |
| Permanent Geoapify area, pause, resume after reboot | yes (`meshcore_fetch`, `meshcore_map`) | scripted server | shared code | to do |
| Wi-Fi manager (passwords, reconnection, loss, Internet) | yes (`meshcore_wifi`, `meshcore_settings`) | pretend networks | — | to do |
| Internet probe | yes (scripted transport) | — | shared code | to do |
| `meshcore_http_esp.c`, `meshcore_wifi_esp.c`, `meshcore_keys_nvs.c` | — | — | **written, not compiled** (no ESP-IDF target here) | to build and validate |
| GPS prefetch | no (no GPS yet) | — | — | with the M003-V21 |

### Connected mapping

**Simulator**:
- Built with OpenSSL (on your machine), the simulator uses **your real
  Internet connection** and the system certificate store.
- `MESHCORE_NET=test` gives the test answers instead (no Internet).
- Wi-Fi is simulated: four pretend networks, demo password `core5-demo`.
  "Core5-Atelier" is remembered at start, so the simulator joins it by
  itself. Internet access itself is checked for real.
- To see a real map: Options › Position and map › Map › SET › API KEYS, enter the CARTO or
  Geoapify key, pick the basemap, then open the Carte page.
- A CARTO key limited to some websites answers 403 ("Accès restreint"):
  create a key without website restriction.

**Downloader** (`src/app/meshcore_tile_fetch.c`):
- At most **2 requests at a time**. Areas and prefetch share the same two
  workers, after the tiles on screen.
- A tile that leaves the screen is dropped from the queue, or cancelled
  while running.
- Answers:
  - 401: key refused; 403: access restricted. The provider stops until a
    new key is entered.
  - 429: quota reached, pause of at least 60 s or per `Retry-After`.
  - 5xx, timeout, TLS or network: pause of 1, 2, 4… up to 60 s.
- Geoapify: local daily counter, stops at 90 % of the 3,000 credits.
- Every file received is **decoded before it enters the cache**.
- `Cache-Control: no-store` is obeyed. A `max-age` shorter than 30 days
  shortens a CARTO tile's life. Geoapify's published policy allows keeping.
- The cache is trimmed to its budget every 200 tiles.
- **CARTO watermark**: an unknown key gets an "API KEY REQUIRED" tile with
  HTTP 200. VÉRIFIER compares tile 2/2/1 with the key to the same tile
  without it: identical means refused. That watermark never enters the
  cache afterwards.
- Failed tiles are asked again every 15 s while Internet is there.
- Losing Internet: the indicator switches to CACHE or HORS LIGNE. The cache
  and permanent maps stay on screen; GPS and MeshCore do not depend on the
  network.

**Wi-Fi** (`src/app/meshcore_wifi.c`, Options › Wi-Fi):
- Switch, network scan (strongest first), joining open and WPA2 networks
  (8 to 63 characters).
- Password typed on the CORE5 keyboard (or pasted), masked, with the eye on the right of the field.
- Remembered networks: in RAM in the simulator; in the encrypted
  `core5_keys` partition on the Tab5, where ESP-IDF's own Wi-Fi storage is
  disabled.
- Automatic reconnection (10 s, then up to 120 s), never after a deliberate
  DÉCONNECTER.
- **Internet access checked on its own**: a request for `/` on CARTO's,
  then Geoapify's servers, without key. Any HTTP answer proves access; a
  DNS, TCP or TLS failure on both means none (a captive portal, for
  instance). Checked every 60 s, or every 15 s while access is missing.
- The status bar shows the real Wi-Fi. Downloads follow Internet access,
  not just the Wi-Fi link.

**Areas and prefetch (Geoapify only)**:
- TÉLÉCHARGER LA ZONE takes a disc around the map centre, with the chosen
  radius (5, 10, 25 or 50 km) and zooms.
- Only missing tiles are asked for. The area is kept in
  `core5/maps/geoapify/<style>`, with a `layer.json`.
- Progress bar, PAUSE, REPRENDRE and ANNULER. Progress is saved at every
  step and comes back paused after a reboot.
- Refused when the estimated size exceeds the free space minus a 32 MiB
  reserve.
- Automatic prefetch (off by default) only starts from a **GPS position**,
  never a default one. It only starts again after moving half the radius,
  and goes to the cache.
- CARTO allows neither: the controls are greyed out, with the reason.

### "Valid keys, empty map" failure (fixed)

Seen on the ThinkPad: CARTO and Geoapify keys checked valid, yet no tile
shown. A key check does not go through the tile chain, so it never proved
that chain worked.

**Causes**, shared by both providers:

1. Without a microSD (the simulator run with no `sdcard` folder, which is
   not in the repository), an online basemap has no cache folder. The
   downloader then refused every tile request (`meshcore_fetcher_request`):
   nothing was ever downloaded.
2. Even when downloaded, a tile reached the screen **only through the
   microSD cache**. No card, a full card or a `no-store` header: the decoded
   tile was thrown away.
3. A tile arriving while its slot was being read (often filled by the lower
   zoom enlarged) could stay enlarged instead of being read again.

**Fix**, same engine, same providers:

- downloaded tiles are kept **in RAM** (6 MiB, 192 tiles at most, least
  recently read out first; PSRAM on the Tab5), and in the card cache too
  when there is a card;
- the tile reader looks: permanent map → microSD cache → RAM → download →
  lower zoom enlarged → graticule;
- asking for a tile no longer needs a microSD;
- a tile invalidated while being read is read again;
- when a provider pause (503, 429) ends, missing tiles are asked again at once.

Nothing is written outside the microSD; RAM is forgotten on closing, within
CARTO's terms (30 days at most) and the `no-store` rule (shown only, never
copied to the card).

### What an empty map says

Never an empty map without a word, one discreet line at the bottom right:
downloading, loading, no Internet, provider error (the real detail),
provider pause, absent/invalid/restricted key or quota, tiles that do not
decode, strict offline, local basemap without card. Once a tile shows, the
basemap attribution is back.

### Map diagnostics

In the simulator, from the repository root (fish, bash or zsh):

```fish
env MESHCORE_MAP_DEBUG=1 ./bin/main
```

One line per step in the terminal: basemap (provider, style), key handed to
the downloader **yes/no**, Internet and transport; request number (provider,
style, z/x/y), answer (HTTP status, MIME type, bytes, image kind), pauses,
tiles not asked and why; decoding, tile ready for rendering and its source;
microSD and RAM reads and writes; centre, zoom, x/y range, tiles asked,
**drawn** (and from where), pending, graticule. **Never a key**, even
partly: not in a line, not in a URL, not from a response body.

To keep it: `env MESHCORE_MAP_DEBUG=1 ./bin/main 2> map.log`.

#### Standalone probe with your real keys

`bin/core5_map_probe carto` or `geoapify [style] [--save]` checks one real
tile (Paris, zoom 12) step by step with the simulator's own code. The key is
asked **without echo** (or read from stdin), never as an argument: not in
the shell history, the process list or the output. Steps: HTTPS request,
content, decoding, for CARTO the same tile without key (watermark), then the
CORE5 chain without a microSD. Exit code 0 when all is well.

### On screen

- **Tiles** of the selected basemap. A missing tile shows a lower zoom of the
  **same** basemap, enlarged. When there is nothing at all, the **graticule**
  (latitude and longitude lines) is left on its own. The graticule is always
  drawn over the tiles, as on a military map.
- **No permanent reticle** at the centre. The **tactical reticle** shows
  only once a position is known (see *Position, reticle and coordinates*).
- **Scale bar** (1, 2 or 5 × 10ⁿ m).
- **Acquisition sequence** while tiles arrive, when more than half of the
  view is missing (and after a basemap change): a reticle hunting then
  locking ("VERROUILLÉ"), typed status lines (basemap, link, tiles received
  with a segmented bar, sector), a sweep and glitches. It stays at least
  0.9 s. No tile at all: "ACQUISITION IMPOSSIBLE". Offline without a microSD
  nothing can come: no sequence, the note says why.
- **Status line**:
  - the indicator, **HORS LIGNE** (offline), **CACHE** (cached tiles shown),
    **EN LIGNE** (online, phase 2) or **HORS LIGNE STRICT** (strict offline);
  - the coordinates of the centre;
  - the zoom, from 2 to 19.
- **Attribution** of the basemap, always visible while its tiles are shown.
  It is never cut. "©" shows as "(c)" until the font has the glyph.
- **Controls**: drag to move; **+ / −** or double tap to zoom; a tap
  recentres (see below); a long press gives the coordinates of the place; ⌖ goes
  back to your position (else to the starting centre).

The map starts on the **capital of the interface language's country** (Paris
in French) until the M003-V21 GPS or a position you enter takes over.
**A default position is never announced on the mesh.**

### Position, reticle and coordinates

**Where your position comes from** (`meshcore_map_position()`), by priority:

1. **GPS**: a fix from the module, while **Options › Position and map › GPS**
   is on (on by default). The first fix recentres the map; later ones move
   the reticle without moving the view.
2. Otherwise the **latest** of:
   - the **fixed position** typed or pasted in Options (coordinates);
   - the **pointed position**: a tap on the map (session only).

While there is none, **there is no reticle**. Your position stays on the
device: **nothing is sent on the mesh** (MeshCore compatibility unchanged).

**On the map**:
- **Tap**: CORE5 waits 0.35 s (a second tap would be a double tap, which
  zooms), then the map **glides** to the point. Without a GPS fix the point
  becomes your **pointed position** and the reticle **locks** on it. With a
  GPS fix a tap only recentres. A drag is never taken for a tap (12 px).
- **Tactical reticle** (`src/ui/meshcore_map_reticle.c`): four brackets come
  in from far away, turning, while a dashed ring closes and long hairlines
  converge; snap (flash, burst, bounce); then a plate types the source
  (POSITION GPS in green, POSITION FIXE, POSITION POINTÉE) and the
  coordinates. Then it stays still with a slow
  pulse every 2.6 s. Only the small area around it is redrawn, during the
  lock-on and the pulses. At 320 × 480 the plate goes under the reticle when
  there is no room on either side.
- **Long press** (0.4 s, finger still): a square marks the point and a card
  opens with its WGS84 coordinates, e.g. `44.49850 N, 0.16600 E` (5
  decimals, about 1 m). **COPIER** puts them in the clipboard, ready to paste
  as the fixed position in Options; **POSITIONNER ICI** makes it your pointed
  position (hidden while the GPS leads). No connection, no outside service.
  ✕, Escape, a tap beside it or a page change closes it.

**Options › Position and map › GPS**:
- **GPS**: switch. The note says whether a fix is received.
- **Fixed position**: **SAISIR / MODIFIER** opens the editor (not a
  sensitive field: copy and paste freely, Ctrl+V or the paste icon).
  Accepted (`meshcore_geo_parse()`), latitude first unless the letters say
  otherwise: `44.49850 N, 0.16600 E` (what the long press copies),
  `44.4985, 0.166`, `44.4985 0.166`, `44,4985; 0,166`, `44,4985 0,166`,
  `N 44.4985 E 0.166`, `33.5 S 70.25 W` (S, W or O for south and west), with
  or without `°`. Unreadable coordinates show in the editor, which stays
  open. **EFFACER** removes the fixed position.

### Providers and terms

Terms checked in December 2026. Read them again before going live.

**CARTO Dark Matter** (`carto/dark_all`), online only:
- A **personal API key** is required: yours, not someone else's.
- Free for non-commercial use up to 5 million requests a month (1 million
  commercial).
- **Device cache limited to 30 days**, and removed if you stop using the
  service.
- **No bulk download**, no prefetch, no permanent storage: CORE5 disables
  these for CARTO.
- Attribution: "© OpenStreetMap contributors © CARTO".
- Without a trusted clock, cached CARTO tiles are not shown (see *Clock*
  below).

**Geoapify**, online and offline:
- Styles: `dark-matter`, `dark-matter-purple-roads` and
  `dark-matter-dark-grey`. Geoapify has **no topographic or relief style**:
  import a custom basemap for relief.
- 256 px PNG tiles, zooms 0–20 on the server; CORE5 stops at zoom 19.
- **Permanent storage**: Geoapify's "open tile policy" lets you cache, store
  and redistribute the tiles. It is stated on the product page and in the
  FAQ, not in the terms and conditions (v5, 2 February 2024). The terms do
  not forbid it.
- **Area download and prefetch**: not forbidden. The terms prohibit any
  "unreasonable" load (judged by Geoapify) and spreading requests over
  several accounts. CORE5 therefore fetches only missing tiles, with
  2 requests at a time and a local quota.
- **Free plan**:
  - 3,000 credits a day and 5 requests per second (×4 for tiles);
  - a tile costs 0.25 credit, so **about 12,000 tiles a day**;
  - limits are "soft": Geoapify emails first, then may block an account
    that keeps exceeding them;
  - CORE5 stops at **90 % of the quota** and resumes the next day (UTC day,
    trusted clock needed).
- Attribution: "Powered by Geoapify" (required on the free plan)
  • "© OpenMapTiles" • "© OpenStreetMap contributors".

**OpenStreetMap** (`osm/sombre`, `osm/standard`, since 0.9.4), online only,
**no key**: the default basemap when no key is saved, so the map works on
first start. Tiles from the OSMF server over HTTPS with CORE5's own
User-Agent; `osm/sombre` is darkened on the Tab5 when decoded. No zone
download or prefetch (the OSMF tile policy forbids offline and bulk use).
Attribution "© OpenStreetMap contributors" stays on the map.

**Approximate position from the Internet address** (not a basemap):
Geoapify IP Geolocation with the Geoapify key, else FreeIPAPI (free, no key).
Map only, never sent on the mesh.

No other tile provider is built into the firmware. Never bulk-download from a
server that forbids it (tile.openstreetmap.org, CARTO…).

Sources:
- CARTO terms: https://carto.com/legal (Basemaps, §8, §9.c, §13)
- Geoapify:
  - Terms: https://www.geoapify.com/terms-and-conditions/
  - Pricing: https://www.geoapify.com/pricing/ and https://www.geoapify.com/pricing-details/
  - Tile policy: https://www.geoapify.com/map-tiles/
  - Documentation: https://apidocs.geoapify.com/docs/maps/map-tiles/

### API keys

In **Options › Position and map › Map › SET › API KEYS** (make a key: [CARTO](https://www.carto.com/basemaps/apikey/), [Geoapify](https://myprojects.geoapify.com/register)), for CARTO and Geoapify:

- **SAISIR**, then **MODIFIER**, open an editor with the CORE5 keyboard.
  The field is masked; the eye on the right of the field shows it while
  typing. The key can be pasted (Ctrl+V or the paste icon), never copied. A
  new key is typed whole: the field is never prefilled.
- **Accepted format**: 16 to 256 characters,
  letters, digits, dot, dash and underscore. Spaces around it are removed.
- A saved key shows only its **last four characters**. **AFFICHER** shows
  it whole for 10 seconds, then it masks itself; closing the sheet masks it
  too.
- **SUPPRIMER** asks **CONFIRMER** (4 seconds), then erases the key from
  memory and storage.
- Offline use **never needs a key**.

**States** (`src/app/meshcore_keys.h`):

| State | Meaning |
| --- | --- |
| Absente | no key |
| Renseignée • non vérifiée | entered, or read back at start-up, never confirmed by the provider |
| Vérification… | a check request is under way |
| Valide | **the provider accepted the key** |
| Invalide | the provider refused it (401), or CARTO treated it as none (watermark) |
| Accès restreint | known key but limited, e.g. to some websites (403) |
| Quota atteint | accepted but over its quota (429) |
| Service indisponible | no answer: offline, server error, timeout |

A key is **never shown as valid without an answer from the provider**.
Changing a key clears the previous verdict. An answer that arrives for a
key changed in the meantime is ignored. In strict offline mode no check is
possible.

**Simulator**:
- Keys stay **in RAM only**: nothing is written to disk or to the logs.
  They are **forgotten when the simulator closes**, and the screen says so.
- With OpenSSL, VÉRIFIER sends a **real request** to the provider (see
  *Connected mapping*). In test mode (`MESHCORE_NET=test`, or without
  OpenSSL), a **test double** answers after 0.7 s with the chosen "Réponse
  de test" (accepted, refused, quota, unavailable). The state then shows
  **"(test simulé)"** (simulated test).
- The tests check that no key reaches the simulated card or the LVGL log.

**Tab5** (`src/platform/esp32/meshcore_keys_nvs.c`, **to be validated on the
hardware**, nothing is built here):
- dedicated NVS partition `core5_keys`, encrypted with ESP-IDF's HMAC
  scheme. The NVS XTS keys derive from an eFuse secret that software cannot
  read: a flash dump is not enough;
- settings: `CONFIG_NVS_SEC_KEY_PROTECT_USING_HMAC=y`,
  `CONFIG_NVS_SEC_HMAC_EFUSE_KEY_ID` (block 0 to 5; the default -1 must be
  changed), and `CONFIG_NVS_ENCRYPTION=y` to also encrypt the default NVS,
  which holds the Wi-Fi credentials;
- for a device that leaves your hands: **flash encryption** (release mode)
  and **secure boot**. Without them, unsigned firmware could ask the HMAC
  peripheral for the same keys;
- logs never print a key, only the ESP-IDF error name. If the partition or
  the HMAC secret is missing, keys stay in RAM and the screen says so;
- the check asks for tile 2/2/1 with the key and records the answer: 200
  valid, 401 invalid, 403 restricted, 429 quota, no answer unavailable; for
  CARTO, the watermark comparison is added.

**Residual risk**: LVGL frees some text buffers of the field without
wiping them, for example when switching between masked and shown. CORE5
wipes the ones it controls: on save, cancel, close and deletion.

### microSD layout

```
/core5/maps/geoapify/<style>/<z>/<x>/<y>.png   permanent Geoapify tiles
/core5/maps/geoapify/<style>/layer.json
/core5/maps/custom/<name>/<z>/<x>/<y>.<png|jpg|bin>   your maps
/core5/maps/custom/<name>/layer.json
/core5/maps/<z>/<x>/<y>.bin                    first CORE5 format (still read)
/core5/cache/carto/dark_all/<z>/<x>/<y>.png    temporary CARTO tiles (30 days max)
/core5/cache/geoapify/<style>/<z>/<x>/<y>.png  temporary Geoapify tiles
/core5/cache/clock.txt                         last trusted time
/core5/cache/geoapify/quota.txt                credits used today
/core5/maps/.download                          progress of a download
```

Common rules:
- 256 × 256 tiles, **EPSG:3857** (Web Mercator), **XYZ** numbering (y counted
  from the north).
- The **cache** is kept apart per provider and style. VIDER LE CACHE only
  removes `core5/cache`.
- **Permanent maps** (`core5/maps`) are never removed automatically. An
  unreadable permanent tile is skipped, never deleted. An unreadable cached
  copy is deleted (it will come again from the server).
- Every write goes to `<file>.part`, is flushed to the card, then renamed: a
  power cut never leaves a half-written tile. Orphaned `.part` files are
  removed when the cache is cleaned.

**layer.json** (required for every permanent map), see the example above.
- **Required fields**: `format` (`png`, `jpg`/`jpeg` or `bin`), `projection`
  (`EPSG:3857`), `minzoom`, `maxzoom`, `attribution`.
- **Optional fields**: `name`, `bounds` (west, south, east, north in
  degrees), `license`, `style`, `scheme` (only `xyz`).
- A refused file is listed, greyed out, in Options › Position and map › Map with the reason.

**Tile lookup order** (never from another basemap):

1. permanent folder of the selected basemap;
2. its cache, while still valid;
3. download (phase 2);
4. a lower zoom of the same basemap, cropped and enlarged (bilinear), up to
   6 levels: also how zooms beyond a map's maximum look;
5. graticule.

### Formats

| Format | Reader | Notes |
| --- | --- | --- |
| PNG | heap-free CORE5 decoder | grey, RGB, palette, grey + alpha, RGBA; 1 to 16 bits; transparency over `#06060B`. **No interlacing** (Adam7): `core5_pack.py` removes it. |
| JPEG | TJpgDec (LVGL) | **baseline** only: `core5_pack.py` re-encodes progressive JPEGs. |
| BIN | direct | RGB565 little endian, raw (131,072 bytes) or after the 12-byte header `"C5T1" \| width u16 LE \| height u16 LE \| format u8 = 1 \| 3 × 0`. |

The format is recognised by content. A truncated file, a bad CRC or a size
other than 256 × 256 is refused: nothing damaged reaches the screen.

### Clock and cache expiry

The age of a cached tile is its file time, set when downloaded, always with
a trusted clock. To judge an age after a reboot, CORE5 uses, in order:

1. a time received since boot (NTP over Wi-Fi, GPS);
2. the real-time clock when plausible: not before the firmware build, nor
   before the last trusted time;
3. otherwise a **lower bound**: the last trusted time kept on the card
   (`core5/cache/clock.txt`, updated hourly) plus the time since boot.

A tile older than the limit by the lower bound certainly is, and is removed.
With only the lower bound, **CARTO** tiles are not shown, since being under
30 days old cannot be proven. Geoapify tiles still are.

### Zooms, scales and volumes

| Zoom | Use |
| --- | --- |
| 2–5 | World and continents |
| 6–8 | Countries |
| 9–11 | Regional travel |
| 12–13 | Towns |
| 14–15 | Roads and paths |
| 16–17 | Hiking and precise navigation |
| 18–19 | Buildings |

Favour **zooms 8 to 14** for large areas: each extra zoom multiplies the tile
count by four.

**Scale depends on latitude** (Web Mercator): one pixel covers
156,543 m × cos(latitude) / 2^zoom. See the scale and volume tables in the
French part: the numbers are the same. The size estimate (about 14 KiB per
dark tile) is to be confirmed on real Geoapify tiles in phase 2.
Options › Position and map › Map shows the estimate for the chosen area before any download.

### Preparing a map on your computer

1. **Get raster tiles whose licence allows offline use**:
   - a map you render yourself from OpenStreetMap data (ODbL: attribution
     "© OpenStreetMap contributors");
   - a QGIS export ("Generate XYZ tiles", MBTiles or folder);
   - Geoapify tiles downloaded with your key.
2. **Pack them for CORE5** with `tools/maps/core5_pack.py` (command above),
   which:
   - reads a raster MBTiles or a `z/x/y` folder (`--tms` for TMS folders);
   - checks every tile;
   - fixes interlaced PNGs and progressive JPEGs;
   - writes `layer.json`.
3. **Copy** `core5/` to the root of the microSD card.
4. Pick the basemap in **Options › Position and map › Map**. Inserted or removed, the card is
   read again by itself.

The **Core5 Map Manager** (desktop app, later) will do all this in one
screen: pick a region, basemap and zooms, see the estimate, prepare the
tiles, import raster MBTiles or PMTiles, export to the card. The engine does
not need it: the firmware embeds neither SQLite nor a vector engine.

### Simulator

- The card is a folder: `MESHCORE_SD`, else `./sdcard`.
- Removing or renaming it acts as removing the card: the Carte page notices
  within a second.
- The tests (`ctest`) cover, without a network:
  - missing, corrupt and expired tiles;
  - card removal and a full card;
  - basemap changes and fast panning (requests dropped);
  - a reboot during a download;
  - a lost connection, the quota reached and a refused key (fake server);
  - navigation without any connection;
  - the whole chain **without a microSD**, down to the pixels (`map_pipeline`).
- To validate on the **real Tab5**: card throughput and heat, PSRAM
  (32 × 128 KiB plus about 1 MiB of buffers), reader thread stack (16 KiB
  advised, `esp_pthread_set_cfg`), card detect, pinch zoom, and all of
  phase 2.
