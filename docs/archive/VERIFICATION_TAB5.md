# Vérifications à faire sur le vrai Tab5

Tout a été développé et testé dans le simulateur SDL (1280 × 720 et 320 × 480),
avec des données fictives. Cette liste reprend ce qui ne peut être confirmé que
sur le M5Stack Tab5 avec le module M5Stack Unit C6L (SX1262 + ESP32-C6).

## Affichage et tactile

- [ ] Rendu CORE5 à l'échelle réelle (5 pouces, 1280 × 720) : lisibilité des
      polices, des lignes d'état mono 11 px et des tics ✓ / ✓✓.
- [ ] Fluidité : animations de l'accueil, du radar et de l'indicateur du module,
      défilement de la liste et des conversations.
- [ ] Tactile : taille des cibles (lignes de 70 px, touches du clavier, boutons
      de 48 px), précision du doigt sur le clavier AZERTY.
- [ ] Appui long (400 ms, valeur LVGL) sur une conversation et sur un message
      non reçu : ni trop court ni trop long. Un glissement doit défiler sans
      ouvrir de menu.
- [ ] Le glissement horizontal dans une conversation ne change pas d'onglet.
- [ ] Champs de saisie : l'œil (36 px) et l'icône de collage se touchent au
      doigt sans déplacer le curseur ; un glissement sur le texte sélectionne ;
      la saisie au clavier CORE5 remplace la sélection. Sur la Tab5, le
      presse-papiers est en mémoire vive (pas de presse-papiers système) et les
      raccourcis Ctrl n'existent pas : ils sont propres au simulateur.

## Barre d'état

- [ ] Heure de l'appareil (horloge et fuseau).
- [ ] Wi-Fi : nombre de barres selon le RSSI réel.
- [ ] Batterie : pourcentage, alerte à 15 %, éclair quand le câble est branché.

## Module radio C6L

- [ ] Indicateur « CONNEXION EN COURS… » puis « MODULE CONNECTÉ » selon l'état
      réel du lien.
- [ ] Cartes radio de l'accueil : fréquence, SF, CR et bande passante lues sur
      le module.
- [ ] Envoi réel d'un message direct : un tic à la transmission, deux tics à
      l'accusé, « non reçu » au délai dépassé, puis « Renvoyer ».
- [ ] Canaux et salons : un tic définitif (« diffusé » / « envoyé au salon »).
- [ ] Limites en octets : 158 en DM ou salon, 160 − (nom + 2) en canal, lettres
      accentuées comprises, sans troncature chez le destinataire.
- [ ] Messages reçus avec retour à la ligne ou caractères de contrôle : le lien
      radio doit les remplacer avant de les donner au modèle.
- [ ] « Supprimer l'historique » : effacement local uniquement, sans effet chez
      les autres ni sur le serveur d'un salon.
- [ ] DISCOVER : seuls répéteurs et capteurs devraient répondre (code
      MeshCore) ; délai d'écoute adapté ; réponses sans nom, nommées à
      l'annonce suivante.
- [ ] Ajout automatique : réglage appliqué à la connexion
      (`CMD_SET_OTHER_PARAMS`, `CMD_SET_AUTOADD_CONFIG`), nœuds trouvés par
      Discover ajoutés par `CMD_ADD_UPDATE_CONTACT`, sans écraser un réglage
      voulu ailleurs.
- [ ] Canaux : `CMD_SET_CHANNEL` dans un emplacement libre ; un canal
      #hashtag créé ici et le même créé dans l'appli MeshCore communiquent
      (même clé, même casse du nom) ; un canal privé partagé par QR rejoint
      depuis un téléphone.
- [ ] QR codes (contact et canal) lus par l'appli MeshCore à l'écran réel ;
      taille des modules suffisante.
- [ ] Scanner : caméra SC2356 (MIPI-CSI) via `esp_video`, décodage QR
      (esp-code-scanner ou quirc) hors du fil LVGL, texte passé à
      `meshcore_scanner_feed()` dans le fil LVGL ; QR de l'appli MeshCore lus
      à 15–30 cm sous éclairage intérieur ; contact ajouté par
      `CMD_ADD_UPDATE_CONTACT` visible ensuite dans l'appli ; canal rejoint
      par `CMD_SET_CHANNEL`. Caméra éteinte quand le viseur est fermé.
- [ ] Carte : microSD montée (FAT32/exFAT) sous `/sdcard`
      (`meshcore_map_set_storage("/sdcard")`) ; 32 tuiles et tampons en PSRAM
      (`MESHCORE_TILES_ALLOC` vers `heap_caps_malloc(..., MALLOC_CAP_SPIRAM)`,
      environ 5 Mio) ; fil de lecture pthread avec 16 Kio de pile et une
      priorité sous MeshCore et LVGL (`esp_pthread_set_cfg`) ; temps de
      lecture et de décodage d'une tuile PNG et JPEG mesuré ; déplacement
      fluide pendant la lecture ; retrait et insertion de la carte (relue en
      une seconde) ; `utime()` et `rename()` sur FAT ; zoom au pincement avec
      `LV_USE_GESTURE_RECOGNITION` (désactivé dans le simulateur).
- [ ] Clés API : partition `core5_keys` dans `partitions.csv`, schéma HMAC
      (`CONFIG_NVS_SEC_KEY_PROTECT_USING_HMAC`, bloc eFuse choisi),
      `meshcore_keys_nvs_backend()` appelé avant `meshcore_map_set_keys()` ;
      clé relue après redémarrage (état « Renseignée • non vérifiée ») ;
      suppression effective ; aucune clé dans les journaux série ; repli en
      mémoire vive signalé si la partition manque ; signature de
      `nvs_flash_generate_keys_v2` vérifiée avec la version d'ESP-IDF.
- [ ] Carte, phase 2 — à compiler d'abord : `meshcore_http_esp.c`,
      `meshcore_wifi_esp.c`, `meshcore_keys_nvs.c` (jamais compilés ici) ;
      ordre de démarrage dans `src/platform/esp32/meshcore_net_esp.h`.
- [ ] Wi-Fi : esp_wifi_remote vers l'ESP32-C6 ; recherche, réseaux ouverts
      et WPA2, mot de passe faux (raison AUTH_FAIL), perte et reconnexion,
      `WIFI_STORAGE_RAM` (rien dans la NVS d'ESP-IDF), réseaux mémorisés
      relus après redémarrage, barre d'état fidèle.
- [ ] Internet : sonde vers basemaps.cartocdn.com et maps.geoapify.com ;
      portail captif ou box sans Internet → « pas d'accès Internet ».
- [ ] HTTPS : bundle de certificats (`CONFIG_MBEDTLS_CERTIFICATE_BUNDLE`),
      certificat refusé si l'heure est fausse (NTP avant les requêtes ?),
      `HTTP_CLIENT` au niveau WARN (aucune URL ni clé dans les journaux
      série), deux téléchargements au plus, mémoire et PSRAM mesurées.
- [ ] CARTO et Geoapify : tuiles réelles, cache sur microSD, filigrane
      CARTO détecté avec une clé fausse, 401/403/429 réels, quota du jour,
      zone permanente, pause et reprise après redémarrage, carte pleine.
- [ ] MeshCore et LVGL restent fluides pendant les téléchargements
      (priorités des tâches, consommation de la batterie).
- [ ] Préchargement GPS avec le M003-V21 (jamais depuis une position par
      défaut).
- [ ] Séquence d'acquisition de la Carte (réticule, lignes tapées) : fluide
      sur l'écran de la Tab5 (redessin complet de la carte à 25 images/s
      tant qu'elle dure), sans ralentir MeshCore.
- [ ] Viseur tactique : verrouillage et pulsation fluides (seule la zone du
      viseur est redessinée) ; toucher du doigt (tolérance 12 px, attente du
      double toucher 0,35 s) et appui long (0,4 s) confortables ; GPS M003-V21
      relié à `meshcore_map_set_position(…, true)` et à
      `meshcore_map_gps_lost()`.
- [ ] Appui long sur la carte : fiche des coordonnées, COPIER puis collage
      dans la position fixe (presse-papiers de la Tab5, en mémoire vive).
- [ ] Fiche d'un nœud : `CMD_SEND_STATUS_REQ` vers un répéteur (réponse
      RepeaterStats décodée : batterie, temps de service, paquets, bruit) et
      `CMD_SEND_TELEMETRY_REQ` vers un capteur (LPP : température, humidité,
      pression, tension) ; délai de réponse réel mesuré, pas de réponse hors
      de portée signalé.
- [ ] Salon : `CMD_SEND_LOGIN` avec et sans mot de passe, réponse
      `PUSH_CODE_LOGIN_SUCCESS` / `LOGIN_FAIL` reflétée ; messages du salon
      reçus après connexion.
- [ ] Suppression : canal vidé par `CMD_SET_CHANNEL` (nom vide, clé nulle)
      et absent après redémarrage ; DM et room retirés par
      `CMD_REMOVE_CONTACT`, absents de `CMD_GET_CONTACTS` ensuite.
- [ ] Nom du nœud : `CMD_SET_ADVERT_NAME` accepté par le C6L, nom relu dans
      SELF_INFO après redémarrage, vu par un autre nœud après ANNONCER ;
      nom de 31 octets avec accents conservé entier.
- [ ] Générateur aléatoire de l'ESP32-P4 actif quand la clé d'un canal privé
      est tirée (`esp_fill_random`).
- [ ] ADVERTISE et ANNONCER : annonce 0 saut reçue par les voisins directs,
      flood relayé par les répéteurs ; « Dernière annonce » à jour.
- [ ] Animations des boutons Discover / Advertise fluides, sans ralentir le reste.

## Firmware bêta écran

Construction et flash : [FIRMWARE_TAB5.md](../FIRMWARE_TAB5.md). Vérifié ici :
le firmware compile et se lie avec ESP-IDF v5.5.6 (sans avertissement dans le
code de CORE5) ; **rien n’a encore tourné sur une vraie Tab5**.

- [ ] Écran reconnu au démarrage (ILI9881C + GT911, ST7123 ou ST7121) et image
      stable, dans le bon sens (rotation 90°, `ROTATION` dans
      `firmware/main/tab5_display.c`), couleurs justes (RGB565).
- [ ] Tactile aligné sur l’image dans les quatre coins (LVGL tourne les points).
- [ ] Fluidité du rendu partiel avec rotation logicielle ; sinon passer à la
      rotation par le PPA de l’ESP32-P4.
- [ ] microSD montée (FAT32), réglages relus au redémarrage.
- [ ] Pas de débordement de pile dans les fils de la carte (24 Kio par défaut,
      `CONFIG_PTHREAD_TASK_STACK_SIZE_DEFAULT`).

## Module GPS (M5Stack GPS v2.1, M5-Bus)

- [ ] Interrupteurs 2 et 7 sur ON ; 5 V du M5-Bus allumé (journal
      « M5-Bus 5 V on ») ; trames reçues sur G7 à 115 200 bauds (« first bytes
      from the GPS module »).
- [ ] Options › Système › GPS : « cherche les satellites », puis position avec
      nombre de satellites et HDOP ; la carte se recentre au premier fix.
- [ ] Perte du fix (module masqué) dite après 5 s ; retour du fix repris.
- [ ] Heure automatique : l’horloge prend l’heure UTC du GPS dans le fuseau.
- [ ] Trames NMEA 4.1 réelles du module (talker GN, champs RMC/GGA) acceptées ;
      compteurs de trames refusées faibles.

## Options

- [ ] Rétroéclairage : brancher `meshcore_device_set_backlight_hook()` sur le
      pilote de la Tab5 (10 à 100 %, 0 en veille) à la place du voile noir du
      simulateur.
- [ ] Son : haut-parleur de la Tab5 (volume, clic au toucher).
- [ ] Heure : `meshcore_device_set_time_hook()` sur le RTC et le fuseau POSIX ;
      heure automatique depuis Internet (SNTP) ou le réseau maillé.
- [ ] Réglages enregistrés sur la microSD (`core5/config/prefs.txt`) et relus
      au démarrage ; sans microSD, garder une copie en NVS.
- [ ] Bluetooth : clavier et souris BLE HID par l'ESP32-C6 via esp_hosted
      (`meshcore_bt_found`, `meshcore_bt_pair_result`,
      `meshcore_bt_set_connected`) ; disposition du clavier appliquée ;
      reconnexion au réveil.
- [ ] Radio : `CMD_SET_RADIO_PARAMS` et `CMD_SET_RADIO_TX_POWER` appliqués par
      le C6L et relus ; refus du module affiché dans l'éditeur.
- [ ] Contacts inactifs : un `CMD_REMOVE_CONTACT` par clé, liste relue ensuite.
- [ ] Filtre de nuit (`LV_BLEND_MODE_MULTIPLY`) : coût du rendu plein écran
      acceptable sur l'ESP32-P4.
- [ ] Veille et verrouillage : le toucher qui réveille ne déclenche rien
      dessous.

## Mémoire

- [ ] Place du modèle (10 conversations × 20 messages, environ 42 Ko) : en PSRAM
      ou à redimensionner.
- [ ] Pile de la tâche LVGL suffisante pour l'écran Messages.
- [ ] Tuiles téléchargées gardées en mémoire vive (6 Mio, 192 tuiles,
      `meshcore_tile_memory.c`) : en PSRAM via `MESHCORE_TILES_ALLOC`, carte
      affichée sans microSD, dès le premier téléchargement.
- [ ] Glyphes absents des polices (émojis, autres alphabets) : affichage
      acceptable ou à traiter.
