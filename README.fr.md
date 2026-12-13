# CORE5

[English](README.md) · **Français**

**Un terminal MeshCore autonome pour la M5Stack Tab5.** CORE5 fait de la Tab5
et d'une radio LoRa M5Stack Unit C6L une messagerie complète, hors réseau :
canaux, messages directs, rooms, répéteurs, carte du maillage et interface
tactile de 5 pouces. Ni téléphone ni application ne sont nécessaires.

![Écran d'accueil de CORE5](docs/images/fr/home.png)

> **État : bêta (0.9.19, décembre 2026).** CORE5 tourne tous les jours sur une
> vraie Tab5 avec un Unit C6L. La première Release GitHub publique est prévue
> avec la 0.9.20. Le [journal des versions](CHANGELOG.fr.md) dit ce qui a
> changé à chaque version.

## Ce que fait CORE5

**Messagerie**
- Canaux (Public, canaux hashtag, canaux privés partagés par QR code),
  messages directs et rooms (avec mot de passe).
- Coches de réception pour les messages directs, renvoi automatique
  (jusqu'à 3 essais, le dernier en flood, puis à nouveau quand le contact est
  entendu).
- Pour un message de canal : combien de fois un répéteur l'a relayé.
- Historique chiffré gardé après un redémarrage (200 messages par
  conversation), pastilles de non-lus, bandeau et carillon de notification,
  Ne pas déranger (aussi programmé chaque jour).

**Réseau et contacts**
- Découverte et annonce, contacts par type (clients, répéteurs, rooms,
  capteurs), recherche par nom ou par clé, favoris, jusqu'à 500 nœuds.
- Fiche d'un nœud : signal, batterie, distance, statut d'un répéteur et
  mesures d'un capteur, **trace-route** avec le SNR de chaque saut.
- Annonce automatique, position dans les annonces (aucune, approximative,
  exacte), ajout automatique et nettoyage des contacts inactifs, relevé radio
  (bruit de fond, RSSI, SNR, temps d'antenne).
- Réglages LoRa parmi les 27 préréglages MeshCore, identifiants de chemin de
  1 à 3 octets.
- QR codes : montrer son contact ou un canal, scanner celui d'un autre avec la
  caméra de la Tab5.

**Carte et position**
- Fonctionne sans aucune clé : OpenStreetMap sombre (par défaut) ou clair.
  CARTO Dark Matter et Geoapify avec ta propre clé, et tes propres tuiles sur
  la microSD.
- Les nœuds MeshCore à leur position annoncée, pincer pour zoomer, élan.
- GPS (M5Stack GPS v2.1 sur le M5-Bus), position fixe, ou zone approximative
  d'après l'adresse Internet (jamais envoyée sur le maillage).
- Radar de l'Accueil avec les 12 nœuds entendus le plus récemment, à leur
  vrai cap et leur vraie distance.

**L'appareil**
- Wi-Fi par l'ESP32-C6 de la Tab5, heure réseau pour la Tab5 et la radio,
  fuseau horaire automatique d'après la position.
- Interface en anglais américain ; packs français et espagnol téléchargés
  depuis les Options.
- Clavier QWERTY, AZERTY ou QWERTZ avec émojis, horloge 12 ou 24 h, thème
  vision nocturne, écran de veille, code PIN, courbe de batterie avec
  l'autonomie.
- Écran de démarrage, pages mémoire et stockage, sauvegardes des réglages,
  vérification automatique des nouvelles versions sur GitHub.

## Captures d'écran

Prises dans le simulateur de CORE5, qui dessine exactement les écrans de la
Tab5 (1280 × 720). Les données y sont simulées.

| | |
| --- | --- |
| ![Messages](docs/images/fr/messages.png) **Messages** : canaux, messages directs, rooms | ![Conversation](docs/images/fr/conversation.png) **Une conversation** avec les coches de réception |
| ![Contacts](docs/images/fr/contacts.png) **Contacts** avec la recherche | ![Trace-route](docs/images/fr/trace-route.png) **Fiche d'un nœud** avec un trace-route |
| ![Options](docs/images/fr/options.png) **Options** en tuiles, réglages rapides en haut | ![Stockage](docs/images/fr/storage.png) **Stockage** : ce que CORE5 garde, nettoyages |
| ![Démarrage](docs/images/fr/boot-screen.png) **Écran de démarrage** | ![Diagnostic](docs/images/fr/diagnostics.png) **Diagnostic** : jauges de mémoire |

## Ce qu'il te faut

| | |
| --- | --- |
| **Indispensable** | Une **M5Stack Tab5** (ESP32-P4 ; l'un de ses trois écrans : ILI9881C, ST7123 ou ST7121) |
| **Indispensable** | Un **M5Stack Unit C6L** sur le port Grove de la Tab5, avec un firmware MeshCore **compagnon** en mode Grove (115 200 bauds ; essayé avec MeshCore 1.19). Un [flasheur web pour le Unit C6L](https://pierre747.github.io/meshcore-m5stack-unit-c6l/) l'installe en un clic depuis Chrome ou Edge |
| Facultatif | Une carte **microSD** (FAT32) : tuiles de carte, journaux, et copie de référence des réglages et de l'historique. Sans carte, tout sauf les tuiles est gardé dans la mémoire de la Tab5 |
| Facultatif | Un module **M5Stack GPS v2.1** sur le M5-Bus (interrupteurs 2 et 7 sur ON) |
| Facultatif | Un réseau Wi-Fi : tuiles de carte, heure réseau, packs de langue, vérification des mises à jour |

CORE5 ne parle à la radio que par des commandes officielles du protocole
compagnon MeshCore : il reste compatible avec tous les appareils et toutes les
applications MeshCore.

## Installer

1. **Télécharge** le dernier paquet depuis les
   [Releases](https://github.com/Pierre747/Core5/releases) et décompresse-le.
2. **Installe esptool** une fois : `pip install esptool` (Python 3).
3. **Garde une copie du firmware d'usine** (conseillé, quelques minutes) :
   ```sh
   esptool --chip esp32p4 -p PORT read-flash 0 0x1000000 tab5-usine.bin
   ```
4. **Vérifie et flashe**, depuis le dossier décompressé :
   ```sh
   sha256sum -c SHA256SUMS
   esptool --chip esp32p4 -p PORT -b 460800 write-flash @flash_args
   ```
   Sur macOS, la vérification se fait avec `shasum -a 256 -c SHA256SUMS`.
   `PORT` vaut `/dev/ttyACM0` sous Linux, `/dev/cu.usbmodem…` sous macOS,
   `COM3` (ou un autre numéro) sous Windows. Si le flash ne démarre pas :
   maintiens BOOT, appuie sur RESET, relâche BOOT, puis recommence.
5. **Démarre** : la Tab5 affiche l'écran de démarrage de CORE5, puis
   l'Accueil. La radio est trouvée toute seule.

Aucune étape ne touche aux eFuses de la puce : tu peux toujours revenir au
firmware d'usine avec
`esptool --chip esp32p4 -p PORT write-flash 0 tab5-usine.bin`.

Le [guide d'utilisation](docs/fr/guide-utilisateur.md) explique chaque écran,
les premiers réglages et quoi faire quand quelque chose ne va pas.

## Mettre à jour

Pour l'instant, une nouvelle version se flashe par USB de la même façon.
CORE5 consulte les Releases GitHub une fois par jour et prévient quand une
nouvelle version sort. La mise à jour depuis les Options, par le Wi-Fi et avec
des images signées, est la prochaine étape (0.9.20).

## Vie privée et sécurité

- Les clés API, les mots de passe Wi-Fi et l'historique des messages sont
  chiffrés avec une clé tirée de la puce de cette Tab5 : la microSD lue
  ailleurs ne montre rien.
- Le code PIN est gardé sous forme d'empreinte salée et étirée, jamais en
  clair.
- Aucune clé, aucun mot de passe ni aucune position n'apparaît dans les
  journaux, même en partie.
- La position approximative tirée de l'adresse Internet reste sur la Tab5 :
  elle n'est jamais annoncée sur le maillage.
- Le code PIN protège l'écran, pas la carte : qui a la Tab5 et sa microSD
  peut les lire. Ni chiffrement de la flash ni secure boot ne sont utilisés.

## Limites connues

- Les mises à jour se font par USB jusqu'à la 0.9.20.
- 10 conversations au plus (canaux, messages directs et rooms ensemble) ;
  500 nœuds, 200 messages par conversation.
- Les claviers et souris Bluetooth ne sont pas encore disponibles (pas de
  pilote sur la Tab5).
- L'interface ne peut pas être agrandie ; le texte est dimensionné pour
  l'écran de 5 pouces de la Tab5.
- Au démarrage, le journal série affiche un avertissement de version de la
  puce Wi-Fi ESP32-C6 (`major version mismatch`) : il est attendu, le Wi-Fi
  marche avec le firmware d'usine du C6, que CORE5 ne met jamais à jour.
- Construit pour les puces ESP32-P4 de révision 1.x, celle des Tab5 essayées
  jusqu'ici (`esptool` l'affiche). Une puce de révision 3.x demande une
  recompilation (voir le [développement](docs/fr/developpement.md)).

## Documentation

- [Guide d'utilisation](docs/fr/guide-utilisateur.md) : installation, premier
  démarrage, chaque écran, dépannage.
- [Journal des versions](CHANGELOG.fr.md) : changements majeurs et mineurs
  de chaque version.
- [Développement](docs/fr/developpement.md) : compiler le simulateur et le
  firmware, lancer les tests.
- Notes techniques : [firmware](docs/FIRMWARE_TAB5.md),
  [cartes](docs/MAPS.md), [modèle de données](docs/DATA_MODEL.md),
  [architecture de l'interface](docs/UI_ARCHITECTURE.md),
  [limites matérielles de la Tab5](docs/CONTRAINTES_TAB5.md).

## Compiler depuis les sources

CORE5 est écrit en C99 avec [LVGL](https://lvgl.io). Les mêmes écrans tournent
dans un simulateur sur ordinateur (SDL2) et sur la Tab5 (ESP-IDF 5.5).

```sh
cmake -S . -B build
cmake --build build -j 4
ctest --test-dir build --output-on-failure
./bin/main
```

Le firmware, les tests avec sanitizers et les commandes du simulateur sont
décrits dans [docs/fr/developpement.md](docs/fr/developpement.md).

## Licence et remerciements

Le code original de CORE5 est sous **licence MIT**, voir [LICENSE](LICENSE).
Le copyright 2026 est attribué collectivement à « MeshCore T5 contributors » ;
cette attribution ne désigne pas une organisation juridique. Le port de
simulateur d'origine
([lvgl/lv_port_pc_vscode](https://github.com/lvgl/lv_port_pc_vscode)) conserve
sa [notice MIT](licence.txt). LVGL, FreeRTOS, ESP-IDF, SDL et les autres
composants tiers gardent leurs licences propres. Les TTF **et les ressources C
dérivées** d'Oxanium et Rajdhani restent sous **SIL Open Font License 1.1**,
et ne sont pas relicenciées sous MIT. Détails :
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

CORE5 est un projet indépendant. [MeshCore](https://github.com/meshcore-dev/MeshCore)
est le protocole et le firmware LoRa maillés et ouverts avec lesquels il
dialogue. Données cartographiques © contributeurs OpenStreetMap ; tuiles CARTO
et Geoapify selon leurs propres conditions ([docs/MAPS.md](docs/MAPS.md)).
