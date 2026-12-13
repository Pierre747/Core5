# Guide d'utilisation de CORE5

[English](../en/user-guide.md) · **Français** · Retour au
[README](../../README.fr.md)

Ce guide concerne CORE5 0.9.19 sur la M5Stack Tab5. Il suit l'ordre dans
lequel on découvre les choses : l'installation, le premier démarrage, puis
chaque écran. Les noms des boutons sont ceux de l'interface en français
(pack français installé) ; en anglais, ils sont dans le
[guide anglais](../en/user-guide.md).

- [1. Avant de commencer](#1-avant-de-commencer)
- [2. Installer CORE5](#2-installer-core5)
- [3. Premier démarrage](#3-premier-démarrage)
- [4. Se déplacer](#4-se-déplacer)
- [5. Accueil](#5-accueil)
- [6. Messages](#6-messages)
- [7. Contacts](#7-contacts)
- [8. Carte](#8-carte)
- [9. Options](#9-options)
- [10. Tes données](#10-tes-données)
- [11. Dépannage](#11-dépannage)

## 1. Avant de commencer

Il te faut :

- une **M5Stack Tab5** ;
- un **M5Stack Unit C6L** branché sur le **port Grove** de la Tab5, avec un
  firmware MeshCore **compagnon** dont la liaison série passe par le
  connecteur Grove (115 200 bauds). CORE5 est le client : il remplace
  l'application du téléphone, la radio fait le travail LoRa ;
- un ordinateur avec Python 3 et un câble USB-C de données.

**Prépare le Unit C6L** avec le [flasheur web pour le Unit C6L](https://pierre747.github.io/meshcore-m5stack-unit-c6l/),
depuis Chrome, Edge ou Opera sur un ordinateur (pas Firefox, Safari ni un
téléphone) :

1. **Débranche d'abord le câble Grove** de la Tab5 : les lignes série de la
   radio sont en 3,3 V seulement.
2. Branche le Unit C6L à l'ordinateur en USB et maintiens son bouton
   **Reset** (côté gauche) 2 secondes pour passer en mode téléchargement.
3. Choisis **Update firmware** (garde clés, contacts et réglages) ou
   **Fresh install / Recovery** (efface tout), puis le port série.
4. Une fois fini, règle l'interface sur Grove (Settings › Interfaces › Mode ›
   Grove, comme l'explique la page du flasheur), puis rebranche le Unit C6L
   sur le port Grove de la Tab5.

Utiles mais facultatifs : une **carte microSD** (FAT32), un module
**M5Stack GPS v2.1** sur le M5-Bus (interrupteurs 2 et 7 sur ON, tous les
autres sur OFF ; à monter Tab5 éteinte) et un **réseau Wi-Fi**.

## 2. Installer CORE5

1. Télécharge le dernier paquet depuis les
   [Releases](https://github.com/Pierre747/Core5/releases) et
   décompresse-le. Il contient le firmware, `flash_args`, une image complète
   (`…-complet.bin`), les packs de langue (`lang/`), `core5_log.py` et
   `SHA256SUMS`.
2. Installe esptool : `pip install esptool`.
3. Branche la Tab5 sur l'ordinateur. Son port est `/dev/ttyACM0` sous Linux
   (accès refusé : `sudo usermod -aG uucp $USER`, ou `dialout` sous Debian et
   Ubuntu, puis rouvre ta session), `/dev/cu.usbmodem…` sous macOS, `COMx`
   sous Windows.
4. **La première fois seulement**, garde une copie complète du firmware
   d'usine (16 Mo, quelques minutes) :
   ```sh
   esptool --chip esp32p4 -p PORT read-flash 0 0x1000000 tab5-usine.bin
   ```
5. Vérifie les fichiers, puis flashe :
   ```sh
   sha256sum -c SHA256SUMS
   esptool --chip esp32p4 -p PORT -b 460800 write-flash @flash_args
   ```
   Si esptool ne se connecte pas : maintiens **BOOT**, appuie sur **RESET**,
   relâche **BOOT**, puis relance la commande.

Flasher CORE5 garde tes réglages, tes clés et ton historique : ils sont sur
la microSD ou dans une partie de la mémoire de la Tab5 que le flash ne touche
pas. Rien ne touche aux eFuses ; pour revenir au firmware d'usine :
`esptool --chip esp32p4 -p PORT write-flash 0 tab5-usine.bin`.

## 3. Premier démarrage

![Écran de démarrage](../images/fr/boot-screen.png)

L'**écran de démarrage** liste chaque étape : écran, stockage, haut-parleur,
clés, module Wi-Fi, écrans, historique des messages, GPS et radio LoRa. Un
point **vert** : c'est fait ; **ambre** : la Tab5 continue sans (pas de
microSD, pas de GPS…) ; **violet** : en cours. Le Wi-Fi et la radio finissent
de démarrer en arrière-plan une fois l'Accueil affiché.

Ensuite, dans cet ordre :

1. **La radio.** La pastille en haut à droite de chaque page dit *MODULE
   CONNECTÉ* dès que le Unit C6L répond. CORE5 lit son nom, ses réglages
   LoRa, ses contacts et ses canaux. *AUCUN MODULE* : voir le
   [dépannage](#11-dépannage).
2. **Ton nom.** Options › Profil et annonces. C'est le nom que les autres
   voient.
3. **Les réglages LoRa.** Options › Radio LoRa › MODIFIER : choisis le
   préréglage MeshCore utilisé autour de toi (par exemple *EU/UK (Narrow)*).
   Tous les nœuds qui te parlent doivent avoir la même fréquence, la même
   bande passante, le même facteur d'étalement et le même taux de codage.
4. **Le Wi-Fi** (facultatif). Options › Wi-Fi : choisis ton réseau, tape le
   mot de passe. L'heure est alors prise sur le réseau pour la Tab5 et pour
   la radio.
5. **La langue** (facultatif). L'interface est en anglais américain.
   Options › Keyboard and language › Language : **GET Français** ou
   **GET Español** télécharge le pack, puis **RESTART**. Sans Internet, copie
   `lang/fr.lang` du paquet dans `core5/lang/` sur la microSD.
6. **Annonce-toi.** Contacts › **ADVERTISE** signale ta présence aux nœuds
   à portée (appui long : en flood, par les répéteurs).

## 4. Se déplacer

- Le **rail à gauche** passe de l'Accueil aux Messages, aux Contacts, à la
  Carte et aux Options.
- La **barre d'état** en haut montre l'heure, le Wi-Fi, la batterie et deux
  petits témoins : une cloche barrée (Ne pas déranger) et un nuage barré
  (Hors ligne).
- Les listes défilent au doigt. Un **appui long** ouvre des actions en plus
  (sur un message, une conversation ou un contact).
- Un **bandeau** en haut annonce un nouveau message, un nouveau contact ou
  une nouvelle version ; le toucher y emmène.
- Le clavier a les lettres, les chiffres, les symboles (`?123`, puis `#+=`)
  et les émojis. Maj deux fois verrouille les majuscules.

## 5. Accueil

![Accueil](../images/fr/home.png)

- Les **réglages LoRa** en service : fréquence, facteur d'étalement (SF),
  taux de codage (CR) et bande passante (BW).
- Le **radar** : les 12 nœuds entendus le plus récemment, à leur vrai cap
  (nord en haut) et leur vraie distance depuis ta position GPS ou fixe. Sans
  position de la Tab5, ils sont tous au bord, avec une note.
- Le panneau **réseau** : nœuds entendus depuis une heure, dernier signal,
  messages non lus, ta dernière annonce, et un bouton **ANNONCE**.

## 6. Messages

![Messages](../images/fr/messages.png)

Trois cartes rangent les conversations : **CHANNELS** (canaux), **DM**
(messages directs) et **ROOMS**. Chacune dit combien de conversations elle
contient ; une **pastille rose** compte les messages non lus. **TOUT LU** les
efface.

Les **canaux** sont des diffusions sans accusé de réception. **+ CANAL**
propose :

- le canal **Public**, ouvert à tous ;
- un **canal #hashtag** : par son nom, lisible par qui le connaît ;
- **créer un canal privé** : une clé est générée ici, à partager par QR
  code ;
- **rejoindre un canal privé** : avec son nom et sa clé de 32 caractères, ou
  en scannant son QR code avec la caméra de la Tab5.

Sous un message que tu as envoyé dans un canal, CORE5 affiche combien de fois
un répéteur l'a relayé. Si aucun relais n'est entendu en 30 s, la bulle passe
au rouge : **appui long › RENVOYER**.

Les **messages directs** ont un accusé de réception (deux coches). Sans
accusé, CORE5 renvoie tout seul, jusqu'à 3 fois (la dernière en flood par
les répéteurs), puis attend que le contact soit entendu et réessaie. **Appui
long › RENVOYER** reste toujours possible.

Les **rooms** sont des serveurs de salon qui gardent l'historique ; CORE5
demande le mot de passe la première fois.

![Une conversation](../images/fr/conversation.png)

- Chaque conversation garde ses **200 derniers messages** ; 50 sont
  affichés, **MESSAGES PLUS ANCIENS** en haut en ajoute 50.
- **Appui long sur un message** : le renvoyer, ou le supprimer de cette Tab5
  (pas chez les autres).
- **Appui long sur une conversation** : supprimer son historique, ou retirer
  le canal.
- **10 conversations** au plus en tout.
- Le compteur à côté du champ dit combien de caractères il reste.

## 7. Contacts

![Contacts](../images/fr/contacts.png)

- **DISCOVER** cherche les nœuds à portée directe ; **ADVERTISE** t'annonce
  (appui long : flood).
- Trois cartes : **CLIENTS** (compagnons et applications), **RÉPÉTEURS**,
  **ROOMS** ; les capteurs apparaissent dans la liste avec leur propre
  marque.
- **Recherche** par nom ou par début de clé (par exemple `C005`).
- **MON QR** montre ton contact en QR code ; **SCANNER** lit celui d'un
  autre.
- Jusqu'à 500 nœuds sont gardés ; la liste en montre 40 à la fois.

**Touche un nœud** pour ouvrir sa fiche :

![Fiche d'un nœud](../images/fr/trace-route.png)

- signal (RSSI, SNR), sauts, dernière annonce, position annoncée et
  distance ;
- **AJOUTER AUX FAVORIS** : un favori n'est jamais retiré par le nettoyage
  des contacts inactifs ;
- **TRACE-ROUTE** : suit la route que la radio connaît vers ce nœud, aller
  et retour, avec le SNR à chaque saut (seuls les répéteurs relaient une
  trace) ;
- **DEMANDER LE STATUT** (répéteur : batterie, bruit, paquets, temps
  d'antenne, durée de fonctionnement) ou **DEMANDER LES MESURES** (capteur) ;
- **AJOUTER AUX CONTACTS** pour un nœud entendu mais que la radio ne garde
  pas.

## 8. Carte

- Le fond par défaut est **OpenStreetMap sombre**, sans aucune clé. Avec ta
  propre clé, **CARTO Dark Matter** ou **Geoapify** ; tes propres tuiles
  peuvent aussi aller sur la microSD (`core5/maps`, voir
  [MAPS.md](../MAPS.md)).
- Glisse pour déplacer, **pince** pour zoomer, **+** et **−**, et la flèche
  pour revenir sur ta position.
- Les nœuds MeshCore apparaissent à la position qu'ils annoncent : disque =
  client, losange = répéteur, carré = room, triangle = capteur. Creux :
  entendu mais pas dans tes contacts ; estompé : pas de nouvelles depuis un
  jour. Touche-en un pour sa fiche.
- Ta position vient du **GPS**, d'une **position fixe** (Options › Position
  et carte), ou d'une **zone approximative** tirée de ton adresse Internet
  quand il n'y a ni l'un ni l'autre (affichée en zone, jamais envoyée sur le
  maillage).
- Les tuiles sont gardées dans un cache sur la microSD ; Options › Stockage
  et sauvegardes › Contenu montre sa taille et peut le vider.

## 9. Options

![Options](../images/fr/options.png)

En haut, les **réglages rapides** d'un seul appui : Wi-Fi, GPS, Vision
nocturne, Ne pas déranger et Hors ligne (plus aucune requête Internet).
Dessous, une tuile par page :

| Page | Ce qu'on y règle |
| --- | --- |
| Profil et annonces | nom, clé publique, annonce automatique, position dans les annonces |
| Radio LoRa | préréglage MeshCore, puissance, identifiants de chemin, relevé radio |
| Contacts | ajout automatique, nettoyage des contacts inactifs |
| Notifications | sons, volume, clic au toucher, Ne pas déranger (aussi programmé), alerte nouveau contact |
| Position et carte | GPS, position fixe, fond de carte, clés API, cache, position approximative |
| Wi-Fi | réseaux, mots de passe, vérification d'Internet |
| Date et heure | heure automatique ou manuelle, fuseau (automatique d'après la position) |
| Stockage et sauvegardes | contenu de la carte, nettoyages, sauvegardes, données de la microSD, réinitialisation |
| Écran et verrouillage | thème, rétroéclairage, écran de veille, veille, verrouillage, code PIN |
| Clavier et langue | QWERTY / AZERTY / QWERTZ, 12 ou 24 h, packs de langue |
| Diagnostic | courbe de batterie, jauges de mémoire, appareil, journaux |
| Mise à jour et à propos | version, RECHERCHER une nouvelle version, vérification automatique |

![Stockage](../images/fr/storage.png)

**Stockage et sauvegardes › Contenu** montre ce que CORE5 garde, par type,
et la place libre. **VIDER** (cache de carte), **EFFACER** (journaux) et
**GARDER LA DERNIÈRE** (sauvegardes) demandent chacun **CONFIRMER**. Les
cartes permanentes, l'historique des messages et les réglages ne s'effacent
jamais d'ici.

**Code PIN** (Écran et verrouillage) : 4 à 6 chiffres, demandé au démarrage
et au déverrouillage. Après 5 erreurs, une attente qui double à chaque fois
(5 minutes au plus). En cas d'oubli : supprime `core5/config/pin.txt` de la
microSD depuis un ordinateur.

## 10. Tes données

Tout ce que garde CORE5 est dans le dossier `core5/` de la microSD, ou dans
la mémoire de la Tab5 quand elle a démarré sans carte :

| Dossier ou fichier | Contenu |
| --- | --- |
| `core5/config/` | réglages (`prefs.txt`, `map.txt`), empreinte du code PIN, nœuds déjà annoncés |
| `core5/history/` | historique des messages, un fichier chiffré par conversation |
| `core5/keys.bin`, `core5/wifi.bin` | clés API et mots de passe Wi-Fi, chiffrés |
| `core5/lang/` | packs de langue |
| `core5/backup/` | réglages exportés (jamais une clé, un mot de passe ou une clé de canal) |
| `core5/logs/` | journaux écrits à la demande pour un rapport de bug |
| `core5/cache/` | tuiles de carte gardées pendant la navigation |
| `core5/maps/` | cartes permanentes que tu ajoutes |
| `core5/battery.txt` | la courbe de batterie |

Les fichiers chiffrés ne se lisent que sur la Tab5 qui les a écrits. CORE5
ne formate jamais la carte.

## 11. Dépannage

**La pastille dit AUCUN MODULE.** Vérifie que le Unit C6L est dans le port
Grove et qu'il a un firmware MeshCore compagnon en mode Grove
([flasheur web](https://pierre747.github.io/meshcore-m5stack-unit-c6l/)). CORE5 essaie les deux câblages tout seul et garde celui
qui répond.

**Personne ne reçoit mes messages.** Tous les nœuds doivent avoir les mêmes
réglages LoRa (Options › Radio LoRa). Annonce-toi (appui long pour le flood)
et regarde le bruit dans le relevé radio.

**Pas de carte.** Sans Wi-Fi, seules les tuiles déjà dans le cache ou sur la
carte s'affichent. Le réglage rapide *Hors ligne* bloque toute requête
Internet.

**L'interface reste en anglais après GET Français.** La langue s'applique
après **RESTART**. Si la page dit que le pack est plus ancien que le
firmware, fais **METTRE À JOUR**.

**Quelque chose ne va pas.** Enregistre un journal : branche la Tab5 sur
l'ordinateur et lance `python3 core5_log.py` (dans le paquet ; il demande
`pip install pyserial`). Il redémarre la Tab5, enregistre 2 minutes et
range le journal dans `~/core5-logs/`. Les clés et les mots de passe n'y
apparaissent jamais. Joins ce fichier à ton signalement sur
[GitHub](https://github.com/Pierre747/Core5/issues).
