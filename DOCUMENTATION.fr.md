# Documentation de CORE5

*[English version](DOCUMENTATION.md)*

Tout sur CORE5, le terminal MeshCore autonome pour la M5Stack Tab5 : ce qu'il
te faut, ta radio, l'installation, chaque écran, tes données, le dépannage et
la compilation depuis les sources. Cette page décrit **CORE5 1.3.0**, la
version stable ; ce qui a changé à chaque version est dans le
[journal des versions](CHANGELOG.fr.md). Les noms des boutons sont ceux de
l'interface en français.

> [!IMPORTANT]
> **CORE5 est ouvert à tous les compagnons MeshCore.** Il n'est plus réservé au
> Unit C6L : un compagnon RAK, Heltec, LilyGO, Seeed… marche tel quel, branché
> en **USB** ou associé en **Bluetooth**. Le Unit C6L reste un très bon choix,
> sur le port Grove.

> [!TIP]
> Un souci ? [Signale-le](#signaler-un-problème) en deux minutes depuis ton
> navigateur : seules les erreurs sont gardées, et c'est toi qui envoies le
> rapport.

<p align="center">
  <img src="docs/images/fr/tour.webp" alt="CORE5 qui démarre, puis l'accueil, la radio, les messages, les contacts, la carte et les options" width="860">
</p>

## Ce qu'il te faut

| Besoin | Quoi |
| --- | --- |
| **Indispensable** | Une **M5Stack Tab5** (ESP32-P4). Ses trois écrans sont reconnus : ILI9881C + GT911, ST7123 et ST7121 |
| **Indispensable** | **Une radio MeshCore**, au choix : un **compagnon MeshCore** (RAK, Heltec, LilyGO, Seeed…) en **USB** ou en **Bluetooth**, ou un **M5Stack Unit C6L** sur le port Grove. Essayé avec MeshCore 1.19 |
| **Indispensable** | Un ordinateur et un câble USB-C **de données**, pour la première installation |
| Facultatif | Une carte **microSD** (FAT32) : tuiles de carte, journaux, et copie de référence des réglages et de l'historique. Sans carte, tout est gardé dans la mémoire de la Tab5, avec une petite carte hors ligne ([Avec ou sans microSD](#avec-ou-sans-microsd)) |
| Facultatif | Un **GPS M5Stack** : le module GPS V2 sur le M5-Bus ([réglages](#le-module-gps-m5stack-v2)), ou un [autre GPS M5Stack](#les-autres-gps-m5stack-à-partir-de-la-0951), sur le M5-Bus ou le port Grove |
| Facultatif | Un réseau **Wi-Fi** : tuiles de carte, heure réseau, packs de langue, mises à jour |

CORE5 est le client : il remplace l'application du téléphone, et ta radio fait
le travail LoRa. Il ne lui parle que par les commandes officielles du protocole
compagnon MeshCore : il reste compatible avec tous les appareils et toutes les
applications MeshCore.

## Le matériel essayé avec CORE5

CORE5 tourne tous les jours sur une Tab5 avec ce matériel : c'est celui que tu
peux acheter sans hésiter.

### Le Unit C6L

<p align="center"><img src="docs/images/hardware/unit-c6l.webp" alt="M5Stack Unit C6L avec ses antennes LoRa et Wi-Fi" width="260"></p>

Le **M5Stack Unit C6L** est une radio LoRa (SX1262) pilotée par un ESP32-C6, en
**868 MHz** (Europe) ou **922 MHz** selon le modèle. Il se branche sur le **port
Grove** de la Tab5 avec le câble fourni, et la Tab5 l'alimente. Il peut aussi
servir de compagnon **Bluetooth**. Voir [Ou : le Unit C6L](#ou--le-unit-c6l)
pour le préparer.

### Le module GPS M5Stack V2

<p align="center"><img src="docs/images/hardware/gps-v2.webp" alt="Module GPS M5Stack V2, puce ATGM336H-6N, vu de dessous avec ses interrupteurs" width="300"></p>

Le **module GPS M5Stack V2** (puce **ATGM336H-6N**) se monte à l'arrière de la
Tab5, sur le **M5-Bus**. Pour qu'il parle à la Tab5 :

| Réglage | Valeur |
| --- | --- |
| Interrupteurs **2 et 7** | **ON** |
| Tous les autres interrupteurs | OFF |
| Liaison série | la Tab5 reçoit sur **G7** et émet sur **G6**, à **115 200 bauds** |
| Alimentation | **5 V** du M5-Bus, allumé par CORE5 au démarrage |
| Restent libres | les GPIO 37 et 38 ; sur le port Grove A, CORE5 ne fait qu'écouter (pour un Unit GPS), sans rien y envoyer |

> [!WARNING]
> Monte ou démonte le module **Tab5 éteinte**. Un interrupteur mal placé ne
> casse rien, mais le GPS ne répond pas : l'écran de démarrage affiche alors
> le GPS en ambre.

Au démarrage, le journal série dit `tab5-gps: listening: M5-Bus (RX G7, TX G6)
and Grove port (RX G54)…` puis `GPS found on the M5-Bus at 115200 bauds`.
Options › **Position et carte** donne le nombre de satellites.

### Les autres GPS M5Stack (à partir de la 0.9.51)

CORE5 lit le **NMEA 0183** standard, quel que soit le fabricant de la puce.
Au démarrage, il **cherche tout seul** où et à quelle vitesse le GPS parle :
sur le **M5-Bus** au dos puis sur le **port Grove**, à **115 200**, **38 400**
puis **9 600 bauds**, environ 2,5 secondes par essai. Il garde le premier
qui envoie des phrases valides et le dit dans le journal série
(`GPS found on the Grove port at 9600 bauds`, par exemple). Si le GPS se tait
plus de 10 secondes, la recherche reprend. Rien à régler dans CORE5, et
**pas besoin de carte microSD**.

| GPS M5Stack | Où le brancher | Vitesse d'origine |
| --- | --- | --- |
| **Module GPS v2.0 / v2.1** (AT6668) | M5-Bus, interrupteurs 2 et 7 sur ON | 115 200 bauds |
| **Module GNSS M135** (u-blox NEO-M9N) | M5-Bus | 38 400 bauds |
| **Module GPS M003**, **COMX GPS** (u-blox NEO-M8N) | M5-Bus | 9 600 bauds |
| **Unit GPS v1.1**, **Unit GPS SMA** (AT6668) | port Grove, par son câble | 115 200 bauds |
| **Unit GPS** (AT6558) | port Grove, par son câble | trouvée seule |

Pour un module du M5-Bus autre que le GPS v2, règle ses interrupteurs pour que
sa **sortie TX arrive sur la broche 15** du M5-Bus et son **entrée RX sur la
broche 16** : ce sont G7 et G6 sur la Tab5. Les numéros d'interrupteurs
changent d'un module à l'autre : suis la sérigraphie du module. Branche
**un seul GPS à la fois** : CORE5 garde le premier qu'il entend.

**Un Unit GPS sur le port Grove : version 0.9.53 ou plus récente.** Un Unit
GPS M5Stack envoie ses phrases sur le **fil blanc** (G54) de son câble. Les
versions 0.9.51 et 0.9.52 écoutaient le fil jaune et ne l'entendaient jamais :
mets à jour avant d'essayer. Le port Grove ne sert qu'à **une chose à la
fois** :

- radio en **COMPAGNON USB** ou **BLUETOOTH** : CORE5 laisse le port Grove au
  GPS et n'y envoie plus rien ;
- radio en **AUTOMATIQUE** : un GPS trouvé sur le port Grove garde le port, et
  la radio attend un compagnon USB ou Bluetooth ;
- radio en **GROVE** (un Unit C6L) : le port est à la radio, pas de Unit GPS
  en même temps ; prends alors un GPS du M5-Bus.

> [!NOTE]
> Seul le module GPS v2 a été essayé sur la Tab5. Les autres suivent les
> fiches de M5Stack (vitesse, broches) : si l'un d'eux n'est pas trouvé,
> envoie le journal série.

### L'antenne GNSS BT-104D (en option)

<p align="center"><img src="docs/images/hardware/gnss-antenna.webp" alt="Antenne GNSS spirale BT-104D" width="220"></p>

Le module GPS est **livré avec sa propre antenne**, qui fonctionne très bien
et se branche directement, **sans adaptateur** : tu n'as besoin de rien
d'autre pour avoir ta position. L'antenne **BT-104D** est un **ajout
facultatif**, vendu à part, qui remplace l'antenne d'origine sur la prise
SMA du module ; **elle seule demande l'adaptateur** décrit plus bas, sans
lequel elle ne fonctionne pas. C'est une antenne **spirale active** (gain
28 dB ± 2) pour la bande L1 de tous les systèmes :
**GPS L1, GLONASS G1, BeiDou B1 et Galileo E1**. Elle mesure 18,5 × 50 mm.

**Pourquoi la BT-104D ? Un choix de confort, pas de nécessité.** L'antenne
livrée avec le module GPS M5Stack v2 est une antenne plate, au bout d'un
**câble d'un mètre**. Elle capte très bien, mais ce câble pend derrière la
Tab5 dès qu'on se déplace. La BT-104D se visse directement sur le module :
plus de câble, la Tab5 reste compacte et se range d'un bloc. Elle convient
donc surtout à un **usage nomade** (à pied, en randonnée, sur le terrain).
Pour un usage à poste fixe, ou si le câble ne te gêne pas, garde l'antenne
d'origine : tu n'as rien à acheter.

<p align="center"><img src="docs/images/hardware/sma-adapter.webp" alt="Adaptateur droit SMA mâle vers SMA femelle qui surélève l'antenne" width="260"></p>
<p align="center"><sub>Un seul adaptateur, montré sous deux angles : à gauche le côté écrou (SMA mâle, avec un <b>picot</b> au centre), qui se visse sur le module GPS ; à droite le côté fileté (SMA femelle, avec un <b>trou</b> au centre), qui reçoit l'antenne.</sub></p>

> [!WARNING]
> **Si tu prends la BT-104D, commande aussi l'adaptateur : sans lui, la
> BT-104D est inutilisable.** Vissée directement sur la prise du module GPS, la base de
> la BT-104D touche le boîtier : on ne peut plus remettre le boîtier
> proprement au dos de la Tab5. Il faut un adaptateur **droit SMA mâle vers
> SMA femelle**, qui la surélève juste assez. Attention à ne pas prendre un
> **RP-SMA** : il se visse aussi, mais ne fait pas le contact.
>
> L'adaptateur utilisé pour CORE5 se commande à part, chez **BEVOTOP RF
> Series Store** sur AliExpress ([son annonce](https://fr.aliexpress.com/item/1005006678793408.html), « Adaptateur droit
> SMA/RP SMA mâle vers RP SMA femelle… 2 pièces/lot »), **modèle n° 4** (pastille en haut à
> gauche de la photo), couleur **« SMA M to SMA F »**. Le lot de deux coûte
> environ 1 €.

Visse l'adaptateur sur la prise du module GPS (côté écrou, SMA mâle),
puis l'antenne sur l'adaptateur (côté fileté, SMA femelle). Il ne change rien au signal ni aux réglages.

<p align="center"><img src="docs/images/hardware/gnss-antenna-mounted.webp" alt="La BT-104D montée sur le module GPS de la Tab5 avec son adaptateur SMA" width="360"></p>

## Ta radio MeshCore

Trois façons de relier ta radio à la Tab5. En **AUTOMATIQUE** (le réglage par
défaut), CORE5 prend l'USB, puis le compagnon Bluetooth associé, puis le port
Grove. Le choix se fait dans l'assistant d'accueil, d'un geste depuis la
pastille **RADIO** de l'accueil, ou dans Options › **Radio LoRa** › **Module
radio**.

![La fenêtre RADIO, ouverte depuis l'accueil](docs/images/fr/radio-sheet.webp)

### Un compagnon USB

> [!IMPORTANT]
> **Un compagnon USB se branche obligatoirement sur le port USB-A de la Tab5.**
> Le port USB-C ne fournit pas de courant et reste réservé à la charge, à
> M5Burner et au journal série : un compagnon branché là n'est pas vu.

1. Ouvre le [flasheur MeshCore](https://flasher.meshcore.io) dans Chrome, Edge
   ou Opera sur un ordinateur, choisis ta carte et le firmware **USB Serial
   Companion**, puis flashe.
2. Branche la carte sur le port **USB-A** de la Tab5 avec un câble de données.
   La Tab5 l'alimente.
3. C'est tout : en AUTOMATIQUE ou en **COMPAGNON USB**, CORE5 la trouve et lit
   son nom, ses réglages LoRa, ses contacts et ses canaux.

> [!WARNING]
> **Prends un câble de données USB simple : pas de câble à LED, pas de câble
> de charge seule.** Un câble lumineux ajoute un petit circuit sur la ligne,
> ou a des fils de données trop faibles : la carte est vue, mais la liaison
> casse sans arrêt (le journal dit `USB transfer failed (status 1), N so
> far`, et la radio reste sur « connexion… »). Un câble de charge seule n'a
> pas de fils de données : rien n'est vu. Le câble livré avec la carte, ou
> n'importe quel câble de données ordinaire, court ou long, fait l'affaire.
>
> **Le câble à LED brouille aussi la radio** (retour d'expérience, issue #9).
> Sur le port USB-A de la Tab5, le petit circuit d'un câble à LED (témoin de
> charge, afficheur de puissance) peut rayonner un peigne de raies jusqu'à
> 868 MHz, juste à côté de l'antenne du compagnon : la radio n'entend presque
> plus le réseau (un seul message reçu en deux jours). Le même câble sur un
> ordinateur ne gênait pas ; remplacé par un câble simple, tout était calme.

**Quelles cartes ?**
- **USB natif** : nRF52840 (Heltec Mesh Node T096 vérifiée, RAK4631, T-Echo,
  T114, Xiao nRF52…), ESP32-S3/C3/C6 qui utilisent leur propre USB (Seeed
  Xiao ESP32-S3 + Wio-SX1262 vérifiée par un utilisateur), RP2040.
- **Puce USB-série** : CP210x (Heltec V2/V3, anciens T-Beam…), CH340/CH341,
  CH9102/CH343 (T-Beam récents…) et FTDI. CORE5 règle la puce à 115 200 bauds
  et laisse ses lignes DTR et RTS au repos, pour que l'ESP32 derrière ne
  redémarre pas. Pas encore vérifié sur une vraie carte : dis-nous si ça marche.

**Matériel non compatible.** La Tab5 le dit elle-même, en bandeau et sous
Connexion, avec l'identifiant USB de l'appareil : un appareil qui n'est pas un
port série (clavier, clé USB, hub), une puce Prolific PL2303, ou une carte qui
ne répond pas en compagnon MeshCore (firmware Bluetooth, répéteur…). Le message
rappelle alors le flasheur MeshCore.

### Ou : un compagnon Bluetooth

Tous les compagnons MeshCore en **firmware Bluetooth** parlent la même langue,
quelle que soit la carte : une seule association marche pour tous.

<p align="center"><img src="docs/images/fr/bluetooth.webp" alt="Associer un compagnon Bluetooth : COMPAGNON BLUETOOTH, la recherche, le compagnon touché, son PIN, puis connecté" width="720"></p>

1. Flashe ton compagnon en firmware **Bluetooth Companion**
   ([flasheur MeshCore](https://flasher.meshcore.io)). Il ne doit pas être
   connecté à un téléphone en même temps : un compagnon ne parle qu'à une
   application, et se cache quand il est déjà connecté.
2. Touche la pastille **RADIO** de l'accueil (ou Options › Radio LoRa ›
   Module radio), puis **COMPAGNON BLUETOOTH**. La recherche (8 s) démarre
   toute seule ; **RECHERCHER** la relance.
3. Touche ton compagnon dans la liste. S'il n'y est pas mais figure dans
   **Autres appareils à proximité**, touche-le aussi : CORE5 vérifie à la
   connexion que c'est bien un compagnon MeshCore.
4. Tape son **PIN** à six chiffres : **123456** par défaut sur les cartes sans
   écran, ou celui affiché sur son écran, puis **OK**. **ANNULER** arrête tout.

La Tab5 se reconnecte ensuite toute seule à chaque démarrage, sans redemander
le PIN. Jusqu'à **quatre compagnons** restent associés : ceux d'avant sont
listés en dessous, un appui passe de l'un à l'autre sans PIN. **OUBLIER**
retire celui utilisé.

Quand le Bluetooth est utilisé :
- l'**icône Bluetooth** à droite de l'heure est lavande quand le compagnon
  répond, ambre pendant la connexion ou après une perte ; un appui ouvre la
  fenêtre RADIO ;
- un **bandeau** prévient si le compagnon est perdu, puis revenu ;
- Options › Radio LoRa donne son **signal** (« signal -61 dBm », avec un
  conseil sous -90 dBm) et la **batterie de la radio**.

Le Bluetooth de la Tab5 est celui de son ESP32-C6 (le module Wi-Fi) : il
démarre en une seconde environ, et seulement si on s'en sert. CORE5 ne modifie
jamais le firmware de l'ESP32-C6.

### Ou : le Unit C6L

Le plus simple est le
**[flasheur web pour le Unit C6L](https://pierre747.github.io/meshcore-m5stack-unit-c6l/)**,
dans Chrome, Edge ou Opera sur un ordinateur (pas Firefox, Safari ni un
téléphone).

1. **Débranche d'abord le câble Grove** de la Tab5.
2. Branche le Unit C6L à l'ordinateur en USB et maintiens son bouton
   **Reset** (côté gauche) 2 secondes pour passer en mode téléchargement.
3. Clique sur **Update firmware** (garde clés, contacts et réglages) ou
   **Fresh install / Recovery** (efface tout), puis choisis le port.
4. Sur le petit écran du C6L : **Settings → Interfaces → Mode → Grove**.
5. Branche le Unit C6L sur le port Grove de la Tab5.

> [!CAUTION]
> Les signaux Grove sont en **3,3 V uniquement**. Ne branche jamais l'USB-C
> du C6L quand il est alimenté par le câble Grove.

Sa propre documentation :
[MeshCore pour le Unit C6L](https://pierre747.github.io/meshcore-m5stack-unit-c6l/documentation/fr/).

### Deux radios à la fois

En AUTOMATIQUE, une radio USB passe devant le port Grove. Rien ne s'abîme, mais
la radio restée sur le Grove garde sa propre identité MeshCore : ses messages
ne s'affichent plus. La Tab5 lui demande toutes les 10 s si elle est encore là
(rien ne part sur les ondes) et affiche **Deux radios branchées … Débranche-la**
en bandeau et dans Options › Radio LoRa, jusqu'à ce qu'elle soit débranchée.

## Installer et mettre à jour

### Installer CORE5

> [!IMPORTANT]
> **M5Burner pour la première installation, le Wi-Fi pour chaque mise à
> jour.** M5Burner efface toute la mémoire de la Tab5 avant d'écrire CORE5.
> Pas de souci la première fois, mais ensuite il effacerait ce que la Tab5
> garde : mots de passe Wi-Fi, code PIN, réglages enregistrés sans microSD.
> Une fois CORE5 installé, mets-le à jour depuis la Tab5, par le Wi-Fi
> ([Mettre à jour](#mettre-à-jour)) : tout est gardé.

#### Option 1 — M5Burner (conseillé)

<p align="center">
  <a href="https://burner.m5stack.com/JJ82DR"><img src="docs/readme/button-burner-fr.svg" alt="Installer CORE5 avec M5Burner" width="440"></a>
</p>

1. Prépare ta radio ([Ta radio MeshCore](#ta-radio-meshcore)).
2. Installe [M5Burner](https://docs.m5stack.com/en/download) (Windows,
   macOS, Linux) et branche la Tab5 à l'ordinateur avec un câble USB-C de
   données.
3. Ouvre [CORE5 sur M5Burner](https://burner.m5stack.com/JJ82DR) (ou cherche
   CORE5 parmi les firmwares de la Tab5 dans l'application), choisis le port
   de la Tab5 et touche **Burn**.
4. La Tab5 redémarre sur CORE5 et son assistant d'accueil s'ouvre. C'est
   fini : les versions suivantes arrivent par le Wi-Fi.

#### Option 2 — Terminal (avancé)

Pour garder d'abord une copie du firmware d'usine, ou travailler hors ligne.
Ces commandes écrivent CORE5 sans effacer le reste de la mémoire.

1. Télécharge le dernier paquet depuis les
   [Releases](https://github.com/Pierre747/Core5/releases/latest) et
   décompresse-le. Il contient le firmware, `flash_args`, une image complète
   (`…-complet.bin`), les packs de langue (`lang/`), `core5_log.py` et
   `SHA256SUMS`.
2. Installe esptool une fois, puis trouve le port de la Tab5 (branche-la
   d'abord) :

   <!-- os -->
   <details><summary>🪟 Windows · PowerShell</summary>

   ```powershell
   py -m pip install esptool
   [System.IO.Ports.SerialPort]::GetPortNames()   # le port de la Tab5, par ex. COM3
   ```

   Il faut Python depuis [python.org](https://www.python.org/downloads/) (case *Add python.exe to PATH*).

   </details>
   <details><summary>🍎 macOS · Terminal</summary>

   ```sh
   brew install pipx && pipx ensurepath   # Homebrew : https://brew.sh
   pipx install esptool                   # dans un nouveau terminal
   ls /dev/cu.usbmodem*                   # le port de la Tab5
   ```

   </details>
   <details><summary>🐧 Linux · bash / fish</summary>

   ```sh
   pipx install esptool                   # Arch, CachyOS : sudo pacman -S esptool
   ls /dev/ttyACM*                        # le port de la Tab5, souvent /dev/ttyACM0
   ```

   Si l'accès est refusé : `sudo usermod -aG uucp $USER` (`dialout` sur Debian et Ubuntu), puis reconnecte-toi.

   </details>
   <!-- /os -->

3. **La première fois seulement**, garde une copie complète du firmware
   d'usine (16 Mo, quelques minutes). Remplace le port par le tien :

   <!-- os -->
   <details><summary>🪟 Windows · PowerShell</summary>

   ```powershell
   py -m esptool --chip esp32p4 -p COM3 read-flash 0 0x1000000 tab5-usine.bin
   ```

   </details>
   <details><summary>🍎 macOS · Terminal</summary>

   ```sh
   esptool --chip esp32p4 -p /dev/cu.usbmodem1101 read-flash 0 0x1000000 tab5-usine.bin
   ```

   </details>
   <details><summary>🐧 Linux · bash / fish</summary>

   ```sh
   esptool --chip esp32p4 -p /dev/ttyACM0 read-flash 0 0x1000000 tab5-usine.bin
   ```

   </details>
   <!-- /os -->

4. Vérifie les fichiers, puis flashe, depuis le dossier décompressé. Chaque
   ligne de la vérification doit dire **OK** :

   <!-- os -->
   <details><summary>🪟 Windows · PowerShell</summary>

   ```powershell
   cd $HOME\Downloads\core5-tab5-1.3.0   # le dossier décompressé
   Get-Content SHA256SUMS | ForEach-Object {
     $hash, $file = $_ -split '\s+', 2
     $file = $file.TrimStart('*')
     if ((Get-FileHash $file -Algorithm SHA256).Hash -eq $hash) { "OK      $file" } else { "FAILED  $file" }
   }
   py -m esptool --chip esp32p4 -p COM3 -b 460800 write-flash "@flash_args"
   ```

   Les guillemets autour de `"@flash_args"` sont nécessaires : sans eux, PowerShell lit `@` à sa façon.

   </details>
   <details><summary>🍎 macOS · Terminal</summary>

   ```sh
   cd ~/Downloads/core5-tab5-1.3.0        # le dossier décompressé
   shasum -a 256 -c SHA256SUMS
   esptool --chip esp32p4 -p /dev/cu.usbmodem1101 -b 460800 write-flash @flash_args
   ```

   </details>
   <details><summary>🐧 Linux · bash / fish</summary>

   ```sh
   cd ~/Téléchargements/core5-tab5-1.3.0  # le dossier décompressé
   sha256sum -c SHA256SUMS
   esptool --chip esp32p4 -p /dev/ttyACM0 -b 460800 write-flash @flash_args
   ```

   </details>
   <!-- /os -->

> [!TIP]
> Si esptool ne se connecte pas : maintiens **BOOT**, appuie sur **RESET**,
> relâche **BOOT**, puis relance la commande.

### Mettre à jour

**Toujours par le Wi-Fi, depuis la Tab5 : tous tes réglages sont gardés.**

![Options › Mise à jour et à propos](docs/images/fr/options-update.webp)

CORE5 consulte les Releases GitHub 3 secondes après l'arrivée d'Internet, puis
une fois par jour, selon tes choix dans Options › **Mise à jour et à propos** :
**Rechercher les mises à jour automatiquement**, et **Proposer aussi les
versions bêta** (coupé : seules les versions stables sont proposées). Quand une
nouvelle version sort : un bandeau, et jusqu'à son installation, une **icône de
mise à jour avec une pastille rose** à côté de l'heure et une **pastille rose
sur Options**. Un appui ouvre la page.

Depuis la 1.1.6, **RECHERCHER** et **INSTALLER** sont côte à côte à droite de
la version, assez grands pour le doigt ; les deux interrupteurs sont plus bas,
après un trait, pour ne pas les toucher par erreur. Ça marche sans carte
microSD.

Touche **INSTALLER**, puis **CONFIRMER** :

1. la Tab5 télécharge la nouvelle version par le Wi-Fi (l'écran reste allumé
   jusqu'au redémarrage) ;
2. elle vérifie sa **signature** : seule une version signée par la même clé
   que celle qui tourne est acceptée. Un fichier abîmé, modifié ou venu
   d'ailleurs est refusé et rien ne change ;
3. elle redémarre dessus, avec un court fondu au noir. La nouvelle version
   démarre « à l'essai » : si elle n'atteint pas les écrans, la Tab5 revient
   toute seule à la précédente. Après 30 s sans souci, elle est gardée.

La mise à jour s'écrit dans une deuxième place réservée de la mémoire : la
version en cours n'est jamais effacée pendant le téléchargement. Sur batterie,
il faut au moins **20 %** pour installer (INSTALLER le dit) ; avec le câble
USB-C, toujours.

> [!WARNING]
> **Ne mets pas à jour avec M5Burner.** Il efface d'abord toute la mémoire :
> mots de passe Wi-Fi, code PIN et réglages gardés dans la Tab5 seraient
> perdus (ce qui est sur la microSD reste). Garde-le pour une première
> installation, ou pour repartir de zéro.

### Revenir au firmware d'usine

Rien ne touche aux eFuses de la puce :

<!-- os -->
<details><summary>🪟 Windows · PowerShell</summary>

```powershell
py -m esptool --chip esp32p4 -p COM3 write-flash 0 tab5-usine.bin
```

</details>
<details><summary>🍎 macOS · Terminal</summary>

```sh
esptool --chip esp32p4 -p /dev/cu.usbmodem1101 write-flash 0 tab5-usine.bin
```

</details>
<details><summary>🐧 Linux · bash / fish</summary>

```sh
esptool --chip esp32p4 -p /dev/ttyACM0 write-flash 0 tab5-usine.bin
```

</details>
<!-- /os -->

### Démarrage sécurisé

Un démarrage qui ne finit pas se répare seul, sans sortir la microSD :

- un démarrage qui n'avance plus pendant 20 s redémarre tout seul ;
- après **deux** démarrages ratés de suite, les réglages du dernier démarrage
  réussi reviennent (ceux qui ont échoué restent dans
  `core5/config/prefs.bad.txt`), et le bandeau **Démarrage sécurisé** le dit ;
- après **quatre**, la Tab5 revient au programme précédent, une seule fois.

Un démarrage est réussi 30 s après l'écran « prêt », ou dès qu'on touche
REDÉMARRER dans les Options.

## Premier démarrage

<p align="center"><img src="docs/images/fr/start.webp" alt="Le démarrage : l'écran s'allume, l'anneau se remplit, l'accueil apparaît ; puis la fermeture et son fondu au noir" width="760"></p>

L'**écran de démarrage** liste chaque étape : écran, stockage, haut-parleur,
clés, module Wi-Fi, écrans, historique des messages, GPS et radio LoRa. Un
point **vert** : c'est fait ; **ambre** : la Tab5 continue sans (pas de
microSD, pas de GPS…) ; **violet** : en cours. L'anneau autour du losange
CORE5 se remplit au fil des étapes. Le Wi-Fi et la radio finissent de démarrer
en arrière-plan une fois l'accueil affiché.

### L'assistant d'accueil

Au tout premier démarrage, un **assistant** s'affiche. Chaque écran a
**PASSER** (rien n'est envoyé) et **TOUT PASSER** (l'assistant se ferme) ;
**RETOUR** revient en arrière.

<p align="center"><img src="docs/images/fr/setup.webp" alt="L'assistant d'accueil, écran par écran" width="760"></p>

1. **Langue et horloge** : anglais, français, espagnol, allemand ou chinois
   (intégrés, sans microSD ni Wi-Fi ; allemand et chinois depuis la 1.0.7) et
   l'heure sur **24 H** ou **12 H**.
2. **Ta radio MeshCore** : AUTOMATIQUE, COMPAGNON USB, COMPAGNON BLUETOOTH
   (recherche et PIN sur place) ou UNIT C6L (GROVE), avec ce qui répond, en
   direct.
3. **Wi-Fi** (facultatif) : les réseaux trouvés, du plus fort au plus faible ;
   le mot de passe reste au-dessus du clavier.
4. **Fuseau horaire**, seulement **sans Wi-Fi** : avec le Wi-Fi, il suit la
   position approximative.
5. **Ton nœud** : son nom et les réglages radio de ta région (par exemple
   *EU/UK (Narrow)*), envoyés ensemble à la radio.
6. **Code PIN** (facultatif).
7. **Prêt** : un récapitulatif, une ligne par écran ; **touche une ligne**
   pour y revenir. **COMMENCER** ferme l'assistant ; CORE5 ne redémarre que si
   la langue a changé.

![Prêt : le récapitulatif](docs/images/fr/setup-6.webp)

L'assistant ne revient plus, sauf si les réglages sont réinitialisés (Options ›
Stockage et sauvegardes › RÉINITIALISER LES RÉGLAGES). Tout ce qu'il règle se
retrouve dans les Options.

Ensuite, **annonce-toi** : Contacts › **ADVERTISE** signale ta présence aux
nœuds à portée (appui long : en flood, par les répéteurs).

## Se déplacer

![L'accueil](docs/images/fr/home.webp)

- Le **rail à gauche** passe de l'Accueil aux Messages, aux Contacts, à la
  Carte et aux Options ; seul l'onglet actif est éclairé.
- La **barre d'état** montre l'heure, l'icône Bluetooth (quand il sert), le
  Wi-Fi et la batterie, une cloche barrée en Ne pas déranger et un nuage barré
  en Hors ligne.
- Les listes défilent au doigt. Un **appui long** ouvre d'autres actions (sur
  un message, une conversation ou un contact).
- Le clavier a les lettres (QWERTY, AZERTY ou QWERTZ), les chiffres, les
  symboles et les émojis. Maj deux fois verrouille les majuscules.
- **Accents (à partir de la 0.9.54)** : garde le doigt appuyé sur une lettre
  (a, c, e, i, l, n, o, s, u, z…) ; ses formes accentuées s'affichent
  au-dessus (à â á ä ã å æ ā ă ą pour a). Touche celle que tu veux : elle
  remplace la lettre ; touche à côté pour garder la lettre. Les majuscules
  ont les leurs. Sans microSD.
- **Émojis et alphabets (à partir de la 0.9.53)** : CORE5 affiche environ
  1 400 émojis en couleur et les drapeaux des pays (🇫🇷, 🇵🇱…), tels qu'ils
  arrivent du réseau ; le clavier en propose 363, rangés par pages. Les
  lettres des langues européennes à alphabet latin s'affichent aussi :
  polonais, tchèque, hongrois, roumain, turc, croate, langues baltes… (ß, å,
  ø, ą, ł, ż, č, ő, ș, ², ½…). Tout est dans le firmware : **pas besoin
  de carte microSD**, ni d'Internet. Un émoji composé de plusieurs autres
  (une famille, un métier) montre ses parties côte à côte, et 1️⃣ s'affiche
  comme 1.
- **Caractères chinois (à partir de la 1.0.7)** : ceux de l'interface en
  chinois (environ 700, en 13 et 20 px, et les titres en grand), dans le
  firmware, sans microSD. Un nom ou un message reçu en chinois montre ces
  caractères-là. **À partir de la 1.0.9**, Options › Clavier et langue ›
  **OBTENIR LES CARACTÈRES CHINOIS** télécharge les 3 000 caractères courants
  qui manquent (environ 0,9 Mo, dans `core5/fonts`), utilisés après un
  redémarrage : il faut le Wi-Fi, **pas de microSD** (sans carte, le fichier
  va dans la mémoire de la Tab5). Les chiffres en exposant (⁰, ⁴ à ⁹) des noms
  de nœuds s'affichent aussi depuis la 1.0.9.

  ![Options › Clavier et langue : packs à jour, caractères chinois](docs/images/fr/options-keyboard.webp)

L'**accueil** montre les réglages LoRa en service (fréquence, SF, CR, BW), le
**nuage de points** des nœuds entendus le plus récemment, à leur vrai cap
(nord en haut) et leur vraie distance depuis ta position, et le panneau
**réseau** : nœuds entendus depuis une heure, dernier signal, messages non lus,
ta dernière annonce et un bouton **ANNONCER**. La pastille **RADIO ·
BLUETOOTH** (ou USB, GROVE) en haut du panneau ouvre la fenêtre RADIO.

**Les bandeaux** annoncent un nouveau message, un nouveau contact, une radio
perdue ou revenue, ou une nouvelle version. Ils glissent depuis le haut ; un
appui y emmène.

<p align="center"><img src="docs/images/fr/banner.webp" alt="Un bandeau de nouveau message qui glisse depuis le haut" width="760"></p>

## Messages

![Messages](docs/images/fr/messages.webp)

Trois cartes rangent les conversations : **CHANNELS** (canaux), **DM**
(messages directs) et **ROOMS**. Chacune dit combien de conversations elle
contient ; une **pastille rose** compte les messages non lus. **TOUT LU** les
efface.

![Une conversation](docs/images/fr/conversation.webp)

- Chaque conversation garde ses **200 derniers messages** : 50 affichés,
  **MESSAGES PLUS ANCIENS** en haut en ajoute 50. Ils reviennent après un
  redémarrage.
- **Appui long sur un message** : ses **Infos**, le renvoyer, le supprimer
  de cette Tab5, ou voir son **chemin sur la carte**.
- **Répondre** (appui long sur un message reçu dans un canal ou un salon) :
  CORE5 met `@[nom]` de l'expéditeur au début de ta réponse, comme les
  applications MeshCore, qui l'affichent comme une mention. Dans une
  conversation privée, tout ce que tu écris va déjà à ce contact. Marche sans
  microSD.
- **Appui long sur une conversation** : supprimer son historique, ou retirer
  le canal.
- **10 conversations** au plus en tout. Le compteur à côté du champ dit
  combien de caractères il reste.

![Le clavier, avec les émojis](docs/images/fr/keyboard.webp)

### Infos d'un message

Un appui long sur n'importe quel message, puis **Infos** : qui l'a envoyé,
quand il a été envoyé (selon l'horloge de l'expéditeur) et reçu, son état, la
route (directe, ou en flood et par combien de répéteurs), le signal (SNR et
RSSI) et combien de fois ta radio l'a entendu. Pour un message reçu,
**Répéteurs traversés** donne chaque chemin entendu, de l'expéditeur jusqu'à
toi, avec le nom des répéteurs connus.

![Les infos d'un message reçu par deux chemins](docs/images/fr/message-info.webp)

<p align="center"><img src="docs/images/fr/info.webp" alt="Appui long sur un message, puis Infos" width="760"></p>

- **CHEMIN SUR LA CARTE** : ce chemin sur la carte, jusqu'à l'expéditeur
  s'il annonce sa position.
- **TRACE-ROUTE** : un trace-route vers l'expéditeur, pour voir la route
  actuelle.
- Ces détails viennent de la radio et restent en mémoire vive : un message
  relu depuis l'historique après un redémarrage ne les a plus. Un message
  arrivé par une **route directe** ne porte pas la liste des répéteurs :
  TRACE-ROUTE montre alors la route vers l'expéditeur.

### Réponses rapides

Le bouton **⚡** à côté du champ propose jusqu'à **10 phrases toutes
prêtes**. Un appui met la phrase dans le champ, après ce qui est déjà tapé :
tu peux la compléter, puis **ENVOYER**. Une phrase trop longue pour la
conversation n'est pas coupée : elle est refusée.

![Les réponses rapides, à côté du champ](docs/images/fr/quick-replies.webp)

Elles se règlent dans **Options › Clavier et langue › Réponses rapides** :
touche une phrase pour la modifier, **↑** la monte, la corbeille la retire,
**AJOUTER** en crée une, **EXEMPLES** remet les exemples. Elles sont gardées
avec ou sans microSD, et comprises dans les sauvegardes.

![Options › Clavier et langue › Réponses rapides](docs/images/fr/options-quick-replies.webp)

### Partager une position (à partir de la 1.2.2)

Le bouton **📍** à côté du champ met **ta position** dans le message, écrite
`44.49850 N, 0.16600 E` (comme **COPIER** l'écrit sur la carte), après ce qui
est déjà tapé. Il prend, dans l'ordre : le **fix GPS**, la **position fixe**
(Options › Position et carte) ou le **point que tu as touché sur la carte**.
Jamais la position approximative (adresse Internet), qui n'est pas là où tu
es : le bouton le dit alors et n'ajoute rien. Une ligne au-dessus du champ
dit quelle position a été mise. Tu peux encore la changer ou l'effacer avant
**ENVOYER**.

![La touche 📍 et une position reçue](docs/images/fr/position-share.webp)

Chaque message qui contient des coordonnées en degrés décimaux (les tiens,
ou venus de n'importe quelle appli MeshCore : `44.4985, 0.166`,
`44.49850 N, 0.16600 E`) affiche **📍 SUR LA CARTE** sous son texte. Les
degrés-minutes (`44° 29.910'`) ne sont pas reconnus ; des nombres avec trop
peu de décimales ne sont pas pris pour une position non plus. Une
touche ouvre la carte sur ce point, avec le nom de l'expéditeur, un trait
depuis ta position et la distance.

![Une position reçue sur la carte](docs/images/fr/position-map.webp)

Sans microSD (les tuiles de carte, si tu veux un fond, sont sur la microSD
ou téléchargées : voir Carte).

### Canaux

Des diffusions, sans accusé de réception. **+ CANAL** propose le canal
**Public**, un **canal #hashtag** (par son nom), **créer un canal privé** (une
clé générée ici, à partager par QR code) et **rejoindre un canal privé** (son
nom et sa clé, ou son QR code scanné avec la caméra de la Tab5).

Sous un message que tu as envoyé, CORE5 affiche combien de fois un répéteur
l'a relayé. Si aucun relais n'est entendu en 30 s, la bulle passe au rouge :
**appui long › Renvoyer**.

**Chemin sur la carte.** Un appui long sur un message relayé propose **Chemin
sur la carte** : le trajet en ambre, de ta position à chaque répéteur qui a
une position connue (numérotés, avec leur nom), la vue cadrée dessus. Un
répéteur inconnu garde son identifiant (ex. « B7 ») ; la croix **✕** efface le
trajet. Pour un message reçu, le trajet va jusqu'à l'expéditeur s'il annonce sa
position.

Le trajet part de ta position : GPS, position fixe ou point choisi sur la carte
(appui long, POSITIONNER ICI). Sans elle, CORE5 prend la dernière position
annoncée par ta radio. Sinon, la position approximative tirée de ton adresse
Internet sert de départ, en **pointillés**, si elle est à moins de 150 km du
premier point du trajet (tu entends ce relais, tu es donc à sa portée). Plus
loin, elle est refusée : une connexion Starlink peut placer la Tab5 à Paris,
et la carte dit à combien de kilomètres elle tombe. Si aucune n'est connue, le
trajet commence au premier répéteur et la carte l'indique. Sans microSD.

### Messages directs et rooms

Les messages directs ont un accusé de réception (deux coches). Sans accusé,
CORE5 renvoie tout seul jusqu'à 3 fois, la dernière en flood par les
répéteurs. **Appui long › Renvoyer** marche toujours.

Les **rooms** sont des serveurs de salon qui gardent l'historique ; CORE5
demande le mot de passe la première fois.

## Contacts

![Contacts](docs/images/fr/contacts.webp)

- **DISCOVER** cherche les nœuds à portée directe ; **ADVERTISE** t'annonce
  (appui long : flood).
- Trois cartes : **CLIENTS** (compagnons et applications), **RÉPÉTEURS**,
  **ROOMS** ; les capteurs ont leur propre marque.
- **Recherche** par nom ou par début de clé (par exemple `C005`).
- **MON QR** montre ton contact en QR code ; **SCANNER** lit celui d'un autre
  avec la caméra. Le lecteur n'accepte que les QR codes MeshCore d'un contact
  ou d'un canal (`meshcore://contact/add` et `meshcore://channel/add`) ; pour
  tout autre code, il affiche **QR code invalide** et continue de viser. Rien
  n'est ajouté ni rejoint avant que tu confirmes. Marche sans microSD.
- Jusqu'à 500 nœuds sont gardés ; la liste en montre 40 à la fois.

<p align="center"><img src="docs/images/fr/discover.webp" alt="DISCOVER : les nœuds à portée répondent un à un" width="760"></p>

### La fiche d'un nœud

Touche un répéteur, ou fais un appui long sur un contact, pour ouvrir sa fiche
(un simple appui sur un contact ouvre sa conversation).

![La fiche d'un répéteur, avec son statut et un trace-route](docs/images/fr/node-sheet.webp)

- Signal (RSSI, SNR), sauts, dernière annonce, position annoncée et distance.
- **AJOUTER AUX FAVORIS** : un favori n'est jamais retiré par le nettoyage
  des contacts inactifs.
- **RENOMMER** : donne-lui le nom que tu veux (voir ci-dessous).
- **TRACE-ROUTE** : suit la route que la radio connaît vers ce nœud, aller et
  retour, avec le SNR à chaque saut.
- **SUR LA CARTE** (quand la route passe par des répéteurs) : la route sur la
  carte, jusqu'au nœud lui-même s'il annonce sa position.
- **DEMANDER LE STATUT** (répéteur : batterie, bruit, paquets, temps
  d'antenne) ou **DEMANDER LES MESURES** (capteur).
- **ADMIN** (répéteur, à partir de la 1.2.0) : le gérer à distance avec son
  mot de passe admin (voir ci-dessous).
- **POINTER** (répéteur, à partir de la 1.2.1) : orienter ton antenne vers
  lui, mesure après mesure (voir ci-dessous).

<p align="center"><img src="docs/images/fr/trace.webp" alt="Un trace-route : envoyé, puis la réponse saut par saut" width="760"></p>

<p align="center"><img src="docs/images/fr/route.webp" alt="SUR LA CARTE : la route d'un contact dessinée sur la carte" width="760"></p>

### Administrer un répéteur à distance (à partir de la 1.2.0)

Si tu as le **mot de passe admin** d'un répéteur, tu le gères depuis la Tab5,
par la radio, sans t'en approcher : fiche du répéteur › **ADMIN**.

![Se connecter en administrateur](docs/images/fr/admin-login.webp)

1. Tape le mot de passe admin, laisse **RETENIR** coché, puis **CONNECTER**.
   Le répéteur répond en quelques secondes (jusqu'à 30 s loin dans le
   réseau).
2. Une fois connecté, un appui suffit pour :
   - **VERSION** : son firmware (`ver`) ;
   - **VOISINS** : les nœuds qu'il entend, avec leur nom quand la Tab5 les
     connaît, depuis quand et leur SNR (`neighbors`) ;
   - **HORLOGE** : son heure (`clock`) ; **METTRE À L'HEURE** la règle sur
     celle de ta radio (`clock sync`) ;
   - **ANNONCE** : il s'annonce tout de suite (`advert`) ;
   - **RENOMMER** : son nom, pour tout le monde cette fois (`set name`) ;
   - **PUISSANCE TX** : sa puissance d'émission en dBm (`set tx`) ;
   - **INTERVALLE D'ANNONCE** : les heures entre deux annonces sur tout le
     réseau, de 3 à 48 (`set flood.advert.interval`) ;
   - **REDÉMARRER** : deux appuis, pour ne pas le faire par erreur. Il ne
     répond pas (il redémarre) : reconnecte-toi un peu plus tard ;
   - **SE DÉCONNECTER**.
3. La **CONSOLE** accepte toutes les commandes du répéteur MeshCore
   (`get radio`, `set advert.interval 240`, `help`…). Elle garde les 16
   dernières commandes avec leurs réponses ; **↑** rappelle les précédentes.

![La console d'administration](docs/images/fr/admin-console.webp)

> [!NOTE]
> Le mot de passe retenu l'est **pour ce répéteur seulement**, chiffré
> (AES-256-GCM) avec la clé de cette Tab5 dans `core5/admin.bin`, comme les
> mots de passe Wi-Fi : sur la microSD, ou dans la **mémoire de la Tab5**
> sans carte. **Pas besoin de microSD.** 16 répéteurs au plus (celui utilisé
> il y a le plus longtemps sort d'abord). **OUBLIER** l'efface ; un mot de
> passe que le répéteur refuse est oublié tout seul. Il n'apparaît jamais
> dans les journaux, et l'effacement d'urgence le supprime.

> [!TIP]
> Un mot de passe qui ne donne que les droits **invité** ne suffit pas : la
> fiche le dit. Une commande à la fois ; sans réponse à temps (répéteur hors
> de portée, message perdu), la ligne le dit et tu peux la renvoyer.

### Pointer ton antenne vers un répéteur (à partir de la 1.2.1)

Pour une antenne directive (Yagi, patch) ou simplement pour trouver le
meilleur endroit : fiche du répéteur › **POINTER**. La Tab5 mesure la liaison
encore et encore, une mesure toutes les 3 à 5 s (un trace-route à chaque
fois).

![Pointage d'antenne](docs/images/fr/pointing.webp)

- **IL T'ENTEND** : le SNR avec lequel le répéteur a reçu ta radio (le sens
  montant) ; **TU L'ENTENDS** : celui avec lequel ta radio a reçu sa réponse.
  En couleur, du rose (faible) au vert (fort), avec le **meilleur** de chaque
  sens depuis l'ouverture.
- **Signal de la réponse** : son RSSI en dBm, et le nombre de mesures
  envoyées et répondues.
- Les **barres** : les 40 dernières mesures, le sens le plus faible de
  chacune ; une barre grise basse, une mesure sans réponse.
- **BIP** : un bip par mesure, plus aigu quand la liaison s'améliore (le sens
  le plus faible compte). Il sonne même en Ne pas déranger, tant que le volume
  n'est pas à 0. **RECOMMENCER** efface l'historique et les meilleurs.
- Tourne l'antenne doucement, un peu à la fois, et attends une mesure avant
  de tourner encore. Les mesures s'arrêtent dès que tu fermes la fenêtre.

Sans microSD. Un SNR au-dessus de 0 dB est confortable ; en dessous de
−7 dB environ (SF8), les messages passent mal.

### Renommer un contact ou un répéteur

**RENOMMER** dans la fiche d'un nœud. Le nom choisi passe avant celui que
donne son administrateur, partout : Contacts, Messages, carte, Accueil,
bandeaux et trace-route. Il reste en place même si l'administrateur change
le sien. Le **nom annoncé** reste visible en petit (« annonce : … ») et la
recherche trouve les deux. **NOM ANNONCÉ** revient au nom d'origine ; un champ
vidé aussi.

![RENOMMER, dans la fiche d'un répéteur](docs/images/fr/rename.webp)

![Le nom choisi, et le nom annoncé en petit](docs/images/fr/contacts-renamed.webp)

> [!NOTE]
> Ce nom reste **sur cette Tab5** : rien n'est envoyé sur les ondes, et ta
> radio garde le nom que le nœud annonce. MeshCore réécrit le nom d'un
> contact à chacune de ses annonces, donc CORE5 le garde lui-même, rattaché à
> la clé publique du nœud (`core5/config/names.txt`). Il survit aux
> redémarrages et aux mises à jour, et il est compris dans les sauvegardes.

Le nom **annoncé**, lui, se met à jour tout seul : un nœud que DISCOVER a
trouvé sans nom (« Répéteur 86FE2E ») prend son nom à sa prochaine annonce,
et un nœud renommé par son administrateur est renommé dans CORE5 aussi.

### Tout ce que DISCOVER apprend des répéteurs

Après chaque DISCOVER, CORE5 interroge un par un les nœuds qui ont répondu
(la ligne sous les boutons dit « interrogation : 2/3 »). Pour chacun :

| Étape | Ce qu'on obtient | Sur les ondes ? |
| --- | --- | --- |
| Fiche de ta radio | nom, **position annoncée**, route, favori | non |
| Cache d'annonces de ta radio | date de sa dernière annonce, nombre de sauts | non |
| Demande anonyme « propriétaire » | son nom, le texte de son propriétaire | oui, à portée directe |
| Demande anonyme « horloge » | son heure (avance, retard), relais coupé | oui |
| Connexion invité (mot de passe vide) | ouvre la suite | oui |
| État | batterie, temps de service, bruit, paquets, temps d'antenne, dernier SNR | oui |
| Firmware | sa version | oui |
| Voisins | les nœuds qu'il entend le mieux, avec leur SNR | oui |

Tout s'affiche dans sa fiche (touche-le dans Contacts), sous les boutons.
Si un répéteur a un mot de passe invité, la fiche le dit et s'arrête là.
Les envois sont espacés, un nœud déjà interrogé il y a moins de 2 minutes
n'est pas redemandé, et rien n'est jamais modifié sur le répéteur.

**La position ne vient que de l'annonce du répéteur lui-même** : si son
administrateur n'a pas réglé de latitude et de longitude, aucun échange ne
peut la donner. Mais CORE5 la reprend maintenant à **chaque** annonce (avant,
seul le nom l'était), et la garde : un répéteur déjà vu reste à sa place
sur la carte et dans le chemin d'un message, même avant sa prochaine annonce.

Ces données vivent dans la **mémoire de la Tab5** (`core5/config/nodes.txt`),
avec ou sans microSD, 64 répéteurs, rooms et capteurs au plus (les plus
anciens sortent d'abord). Les positions des personnes ne sont pas gardées.
L'effacement d'urgence les efface.

## Carte

![La carte, avec le chemin d'un message](docs/images/fr/map-path.webp)

- Sans aucune clé, le fond est **OpenStreetMap sombre** (ou clair). Avec ta
  propre clé, **CARTO Dark Matter** ou **Geoapify**, et depuis la 1.0.9 leurs
  versions claires **CARTO Positron** et **Geoapify Positron**. Avec le thème
  **JOUR**, une carte sombre (Dark Matter, OpenStreetMap sombre) est
  éclaircie à l'affichage : fond clair, routes et textes sombres (1.0.11). En
  vision nocturne, on retrouve la carte sombre en rouge. Tes propres tuiles
  peuvent aller sur la microSD dans `core5/maps` ([notes sur les
  cartes](docs/MAPS.md)).
- Glisse pour déplacer, **pince** pour zoomer, **+** et **−**, la flèche pour
  revenir sur ta position. Un appui long donne les coordonnées du point.
- Les nœuds apparaissent à la position qu'ils annoncent : disque = client,
  losange = répéteur, carré = room, triangle = capteur. Creux : entendu mais
  pas dans tes contacts ; estompé : pas de nouvelles depuis un jour.
- Ta position vient du **GPS**, d'une **position fixe** (Options › Position
  et carte), d'un **point choisi sur la carte** (POSITIONNER ICI), ou d'une
  **zone approximative** tirée de ton adresse Internet. Cette zone n'est
  jamais envoyée sur le maillage.
- Pour enlever un point choisi, touche son marqueur : sa fiche
  **POSITION POINTÉE** s'ouvre, **RETIRER** rend la main au GPS, à la
  position fixe ou à la zone approximative. Marche sans microSD.
- Les tuiles sont gardées dans un cache sur la microSD ou, sans carte, dans
  un petit cache de la mémoire de la Tab5 (environ 1,5 Mo) ; Options ›
  Stockage et sauvegardes montre sa taille et le vide.

*Sur les images de cette page, le simulateur est hors ligne : la carte n'a pas
de fond, seulement sa grille.*

### Obtenir une clé de carte (facultatif)

OpenStreetMap marche sans rien faire. Pour le fond **CARTO Dark Matter** ou
pour **Geoapify**, il te faut ta propre clé, gratuite :

| Fournisseur | Où créer ta clé | Ce qu'il faut savoir |
| --- | --- | --- |
| **CARTO** (Dark Matter) | [carto.com/basemaps/apikey](https://www.carto.com/basemaps/apikey/) | Sans compte : la clé arrive par e-mail en une minute. Gratuite pour un usage non commercial (jusqu'à 5 millions de tuiles par mois). En ligne seulement |
| **Geoapify** | [myprojects.geoapify.com/register](https://myprojects.geoapify.com/register) | Un compte gratuit, sans carte bancaire. Crée un projet : sa première clé est faite toute seule, copie-la. Sert aussi aux cartes hors ligne et à la position approximative |

Puis, sur la Tab5 : Options › **Position et carte** › Carte › **RÉGLER** ›
**CLÉS API** › **SAISIR**, et colle ou tape la clé. CORE5 la vérifie auprès du
fournisseur : elle n'est dite valide que s'il l'accepte. Elle est gardée
chiffrée pour cette Tab5, n'apparaît que par ses quatre derniers caractères et
jamais dans un journal ([détails sur les clés](docs/MAPS.md#clés-api)).

## Options

![Options](docs/images/fr/options.webp)

En haut, les **réglages rapides** d'un seul appui : Wi-Fi, GPS, Vision
nocturne, Ne pas déranger et Hors ligne (plus aucune requête Internet).
Dessous, une tuile par page. Pour revenir aux tuiles depuis une page :
**‹ OPTIONS**, ou **Options** dans la barre de gauche (1.0.12).

| Page | Ce qu'on y règle |
| --- | --- |
| Profil et annonces | nom, clé publique, annonce automatique, position dans les annonces |
| Radio LoRa | module radio (AUTOMATIQUE, USB, Bluetooth, Grove), préréglage MeshCore, puissance, identifiants de chemin, relevé radio |
| Contacts | ajout automatique, nettoyage des contacts inactifs |
| Notifications | sons, volume, clic au toucher, Ne pas déranger (aussi programmé), alerte nouveau contact |
| Position et carte | GPS, position fixe, fond de carte, clés API, cache, position approximative |
| Wi-Fi | réseaux, mots de passe, vérification d'Internet |
| Date et heure | heure automatique ou manuelle, fuseau (automatique d'après la position) |
| Stockage et sauvegardes | contenu de la carte, nettoyages, sauvegardes, données de la microSD, réinitialisation |
| Écran et verrouillage | thème, rétroéclairage, taille du texte, animations, écran de veille, veille, verrouillage, code PIN, effacement d'urgence |
| Clavier et langue | QWERTY, AZERTY ou QWERTZ, 12 ou 24 h, packs de langue, réponses rapides |
| Diagnostic | courbe de batterie, mémoire, appareil, journaux, signaler un problème |
| Mise à jour et à propos | version, RECHERCHER, vérification automatique, versions bêta |

### Radio LoRa

![Options › Radio LoRa](docs/images/fr/options-radio.webp)

**Module radio** choisit la liaison et montre ce qui répond, la batterie de la
radio et, en Bluetooth, la recherche et le PIN. **MODIFIER** change le
préréglage MeshCore : tous les nœuds qui te parlent doivent avoir la même
fréquence, la même bande passante, le même facteur d'étalement et le même taux
de codage.

### Écran et verrouillage

![Options › Écran et verrouillage](docs/images/fr/options-screen.webp)

![Les quatre thèmes : violet, ambre, glacier et jour](docs/images/fr/themes.webp)

- **Thème (à partir de la 1.0.7)** : les couleurs des écrans, **VIOLET** (celles
  d'origine), **AMBRE** (ambre sur noir chaud, façon terminal radio),
  **GLACIER** (bleu glacier et menthe sur bleu nuit) ou **JOUR** (clair, texte
  sombre, pour lire en plein soleil). Les écrans prennent leurs couleurs en
  se construisant : un nouveau thème s'applique après **REDÉMARRER**. Sans
  microSD.
- **Rétroéclairage** : de **1 %** à 100 % (depuis la 1.1.4 ; 10 % avant), par
  pas de 1 % sous 10 % et de 5 % au-dessus : les valeurs les plus basses
  économisent le plus, utile sans la batterie. Glisse le bouton, ou utilise
  **−** et **+** pour des pas exacts (1.1.5). Sur certains écrans (ST7121),
  la lumière ne baisse plus sous environ 25 % : c'est le circuit de l'écran,
  qui garde un courant minimal, quelle que soit la fréquence (vérifié à
  200 Hz, 1 kHz, 5 kHz et 20 kHz). Pour la nuit, utilise plutôt la **vision
  nocturne**. Sans microSD.
- **Vision nocturne** : NORMAL ou VISION NOCTURNE, un filtre rouge sur tout
  l'écran pour garder ta vision de nuit, par-dessus n'importe quel thème ; il
  s'applique tout de suite. Avec le thème **JOUR** (1.0.9), le filtre inverse
  d'abord la luminosité : le fond clair devient noir et le texte rouge vif,
  comme avec les thèmes sombres ; depuis la 1.0.10, les sous-titres gris, les
  bordures et les accents y sont aussi lisibles que sur un thème sombre.

  ![Options en vision nocturne : thème violet et thème jour](docs/images/fr/night.webp)
- **Vision nocturne automatique (1.0.12)**, une option, **ARRÊT** par défaut :
  **HEURES** (de 21 h à 7 h au départ, réglables par demi-heure, comme le « Ne
  pas déranger » programmé) ou **SOLEIL** (du coucher au lever du soleil,
  calculés d'après la position de la Tab5 et la date ; sans position, les
  heures). Le bouton rapide Vision nocturne la change toujours à la main
  jusqu'au prochain passage. Sans microSD.
- **Taille du texte** : NORMAL ou GRAND, dessinés nets à leur taille ;
  s'applique après **REDÉMARRER**.
- **Animations** (activées par défaut) : l'écran s'allume en fondu au
  démarrage, un fondu au noir à la fermeture, les bandeaux glissent. Les
  fondus sont faits par le rétroéclairage : ils ne coûtent rien au dessin.
- **Écran de veille (1.0.9)** : trois styles, **HORLOGE** (l'heure, la date et
  trois pastilles), **RADAR** (un balayage lent au-dessus des nœuds entendus,
  placés comme sur l'accueil, l'heure dessous) et **TABLEAU DE GARDE** (l'heure
  et un court relevé : messages non lus, nœuds entendus, le dernier entendu,
  la radio, la batterie). Sans microSD.

  ![Écran de veille RADAR](docs/images/fr/saver-radar.webp)

  ![Écran de veille TABLEAU DE GARDE](docs/images/fr/saver-board.webp)
- **Veille et verrouillage** : écran de veille (heure et résumé), extinction,
  verrouillage, et le **code PIN** (4 à 6 chiffres ; après 5 erreurs, une
  attente qui double à chaque fois, 5 minutes au plus).
- **Effacement d'urgence**, sous le code PIN (voir plus bas).

### Position et carte, Wi-Fi

![Options › Position et carte](docs/images/fr/options-position.webp)

![Le Wi-Fi : les réseaux trouvés](docs/images/fr/options-wifi.webp)

### Stockage et sauvegardes

![Options › Stockage et sauvegardes](docs/images/fr/options-storage.webp)

**Contenu** montre ce que CORE5 garde, par type, et la place libre. **VIDER**
(cache de carte), **EFFACER** (journaux) et **GARDER LA DERNIÈRE**
(sauvegardes) demandent chacun **CONFIRMER**. Les cartes permanentes,
l'historique des messages et les réglages ne s'effacent jamais d'ici.

### Diagnostic

![Options › Diagnostic](docs/images/fr/options-diagnostic.webp)

La courbe de batterie, la mémoire de la Tab5 et de la microSD, l'appareil, les
journaux, et **Signaler un problème** avec le QR code de la page de
signalement.

Depuis la 1.1.7, les journaux gardent aussi les **sous-alimentations de
l'écran** (le flash bleu-cyan, avec l'heure) et le moment où le journal USB
n'est plus lu par l'ordinateur.

## Tes données et ta vie privée

Tout ce que garde CORE5 est dans le dossier `core5/` de la microSD, ou dans
la mémoire de la Tab5 quand elle a démarré sans carte :

| Dossier ou fichier | Contenu |
| --- | --- |
| `core5/config/` | réglages (`prefs.txt`, `map.txt`), empreinte du code PIN, nœuds déjà annoncés, noms donnés aux nœuds (`names.txt`), réponses rapides (`quick_replies.txt`) |
| `core5/history/` | historique des messages, un fichier chiffré par conversation |
| `core5/keys.bin`, `core5/wifi.bin`, `core5/admin.bin` | clés API, mots de passe Wi-Fi et mots de passe admin des répéteurs (1.2.0), chiffrés |
| `core5/lang/` | packs de langue |
| `core5/backup/` | réglages exportés (jamais une clé, un mot de passe ou une clé de canal) |
| `core5/logs/` | journaux écrits à la demande pour un signalement |
| `core5/cache/` | tuiles de carte gardées pendant la navigation |
| `core5/maps/` | cartes permanentes que tu ajoutes |
| `core5/battery.txt` | la courbe de batterie |

- Les clés, les mots de passe Wi-Fi et l'historique sont chiffrés
  (AES-256-GCM) avec une clé tirée de la puce de cette Tab5 : la carte lue
  ailleurs ne montre rien.
- Le code PIN est gardé sous forme d'empreinte salée et étirée, jamais en
  clair. Les clés du compagnon Bluetooth restent dans la Tab5, jamais dans
  les réglages.
- Aucune clé, aucun mot de passe ni aucune position n'apparaît dans les
  journaux, même en partie.
- CORE5 ne formate jamais la carte.

### Avec ou sans microSD

La Tab5 a sa propre mémoire de stockage (environ 3,9 Mo, dans la flash),
utilisée automatiquement quand elle démarre sans carte. Les mises à jour par
le Wi-Fi ne l'effacent jamais.

| | Sans microSD | Avec microSD |
| --- | --- | --- |
| Réglages, code PIN, langue, packs de langue | ✅ mémoire de la Tab5 | ✅ |
| Historique des messages (chiffré), nœuds déjà vus | ✅ mémoire de la Tab5 (3,9 Mo partagés) | ✅ |
| Mots de passe Wi-Fi, clés API des cartes, mots de passe admin des répéteurs | ✅ mémoire de la Tab5 | ✅ |
| Noms donnés aux nœuds, réponses rapides | ✅ mémoire de la Tab5 | ✅ |
| Ce que DISCOVER apprend des répéteurs (positions, propriétaires…) | ✅ mémoire de la Tab5 | ✅ mémoire de la Tab5 aussi |
| Courbe de batterie | ✅ mémoire de la Tab5 | ✅ |
| Sauvegardes et restauration | ✅ mémoire de la Tab5, et une copie sur l'ordinateur par **ENVOYER PAR USB** (0.9.51) | ✅ copiable sur un ordinateur |
| Mises à jour par le Wi-Fi | ✅ | ✅ |
| Heure juste dès l'allumage (horloge de la Tab5, 0.9.51) | ✅ | ✅ |
| Carte **en ligne** | ✅ petit cache d'environ 1,5 Mo dans la mémoire de la Tab5 (0.9.53) | ✅ gardées en cache (512 Mo par défaut) |
| Infos d'un message | ✅ (mémoire vive, jamais gardées) | ✅ (pareil) |
| **Zones de carte téléchargées**, cartes permanentes (`core5/maps`) | ❌ | ✅ |
| **Journaux** (GÉNÉRER LES JOURNAUX, `core5_log.py --sd`) | ✅ mémoire de la Tab5, les 3 derniers gardés (0.9.51) | ✅ |

En bref : **seules les zones de carte téléchargées et les cartes permanentes
demandent une microSD.**

### Sans carte microSD : tirer le meilleur de CORE5 (à partir de la 0.9.51)

Une Tab5 sans microSD fait presque tout. Quatre réglages et habitudes pour en
profiter au mieux :

1. **L'heure juste dès l'allumage.** La Tab5 a sa propre horloge (RX8130CE),
   qui continue de tourner Tab5 éteinte tant que la batterie est en place.
   CORE5 la remet à l'heure à chaque heure sûre (GPS ou réseau) et la lit à
   l'allumage : l'heure est juste avant même le Wi-Fi ou le GPS. Le journal
   série dit `time from the Tab5 clock: …`. Une heure réglée à la main y est
   gardée aussi, mais n'est jamais donnée à ta radio comme une heure sûre.
   Batterie retirée trop longtemps, l'horloge perd l'heure : CORE5 attend
   alors le GPS ou le réseau, comme avant.
2. **Une petite carte hors ligne, toute seule.** Les tuiles de la carte en
   ligne que tu regardes sont gardées dans la mémoire de la Tab5, jusqu'à
   environ **1,5 Mo** (quelques dizaines de tuiles) : ton quartier et les
   endroits où tu vas souvent restent affichés sans Internet. Les plus
   anciennes partent d'elles-mêmes. Pour l'avoir : regarde une fois, avec le
   Wi-Fi, les endroits que tu veux garder, aux zooms qui t'intéressent. Les
   zones téléchargées d'avance et les cartes permanentes restent réservées à
   la microSD : elles rempliraient la mémoire.
3. **Les journaux dans la mémoire de la Tab5.** Options › Diagnostic ›
   **Journaux** › **GÉNÉRER LES JOURNAUX** les écrit dans la mémoire de la
   Tab5 ; les **3 derniers** sont gardés, les plus anciens partent seuls.
   **ENVOYER PAR USB** les passe ensuite à l'ordinateur, Tab5 branchée
   ([core5_log.py](#sans-la-page--core5_logpy)) :

   <!-- os -->
   <details><summary>🪟 Windows · PowerShell</summary>

   ```powershell
   py core5_log.py -p COM3 --sd        # puis ENVOYER PAR USB sur la Tab5
   ```

   </details>
   <details><summary>🍎 macOS · Terminal</summary>

   ```sh
   ~/core5-venv/bin/python3 core5_log.py -p /dev/cu.usbmodem1101 --sd # puis ENVOYER PAR USB sur la Tab5
   ```

   </details>
   <details><summary>🐧 Linux · bash / fish</summary>

   ```sh
   python3 core5_log.py --sd           # puis ENVOYER PAR USB sur la Tab5
   ```

   </details>
   <!-- /os -->
4. **Une sauvegarde à l'abri sur l'ordinateur.** Options › Diagnostic ›
   **Sauvegardes** › **EXPORTER** l'écrit dans la mémoire de la Tab5, puis
   **ENVOYER PAR USB** en envoie une copie exacte à l'ordinateur, avec la même
   commande `core5_log.py --sd`. Garde ce fichier : pour le remettre
   dans une Tab5, copie-le dans `core5/backup` d'une microSD, puis
   **RESTAURER**. La restauration directe depuis l'ordinateur n'existe pas
   encore.

### Effacement d'urgence

Options › Écran et verrouillage › **MAINTENIR POUR TOUT EFFACER** (un appui
long), puis **EFFACER**. D'un coup, CORE5 :

1. retire tous les contacts et répéteurs gardés par **ta radio** ;
2. efface l'historique des messages, les positions entendues, les mots de
   passe Wi-Fi, les mots de passe admin des répéteurs, les clés de carte, les noms donnés aux nœuds, les réponses
   rapides, les sauvegardes, les journaux et le cache de carte, sur la
   microSD **et** dans la mémoire de la Tab5 ;
3. redémarre.

Les réglages, le code PIN, les packs de langue et les cartes permanentes
restent. Les canaux gardés par la radio aussi : retire un canal privé depuis
Messages si besoin.

![Effacement d'urgence](docs/images/fr/wipe.webp)

> [!NOTE]
> Les fichiers sont supprimés, pas écrasés. Ce qui était chiffré (historique,
> clés, mots de passe Wi-Fi) reste illisible sans cette Tab5 de toute façon ;
> pour le reste, un outil de récupération pourrait encore retrouver des traces
> sur la microSD.

> [!WARNING]
> Le code PIN protège l'écran, pas la carte : qui a la Tab5 et sa microSD
> peut les lire. Ni chiffrement de la flash ni secure boot ne sont utilisés.
> Code PIN oublié : supprime `core5/config/pin.txt` de la carte depuis un
> ordinateur.

## Signaler un problème

Le plus rapide pour faire corriger un problème : la **page de signalement**
enregistre le journal de la Tab5 dans ton navigateur, ne garde que ce qui
aide, et te laisse l'envoyer.

<p align="center">
  <a href="https://pierre747.github.io/Core5/report/"><img src="docs/readme/button-report-fr.svg" alt="Signaler un problème" width="440"></a>
</p>

### Avec la page de signalement (conseillé)

1. Branche la Tab5 à un ordinateur avec un câble USB-C **de données** et
   ouvre [pierre747.github.io/Core5/report](https://pierre747.github.io/Core5/report/)
   (ou scanne le QR code d'Options › Diagnostic) dans **Chrome, Edge ou
   Opera** (Firefox et Safari ne savent pas parler à un port série USB).
   Ferme d'abord tout autre programme qui utilise le port.
2. Touche **CONNECTER** et choisis la Tab5 (*USB JTAG/serial debug unit*).
   Laisse *Redémarrer la Tab5 d'abord* coché : son démarrage fait partie du
   rapport.
3. Refais, sur la Tab5, ce qui ne va pas. Puis touche **ARRÊTER**.
4. Facultatif : pour ajouter les journaux (microSD ou mémoire de la Tab5), pendant
   l'enregistrement, sur la Tab5 : Options › Diagnostic › **GÉNÉRER LES
   JOURNAUX**, puis **ENVOYER PAR USB**.
5. Écris en quelques mots ce qui s'est passé, relis le rapport, puis
   **TÉLÉCHARGER LE RAPPORT**, **COPIER**, ou **OUVRIR UN TICKET GITHUB**.

### Ce que le rapport garde, et ce qu'il ne fait jamais

| Gardé | Laissé de côté ou masqué |
| --- | --- |
| La version et le build du firmware, la raison du démarrage, l'écran | Toutes les lignes d'information : noms, réseaux, positions, messages |
| Les avertissements et les erreurs, comptés, un exemple de chaque | Les noms entre guillemets (réseaux Wi-Fi, nœuds), les adresses IP et MAC |
| Un rapport de plantage, s'il y en a un | Les longues suites hexadécimales (clés), les valeurs `key=` et `password=` |
| Les lignes de problème des journaux de la microSD | Les images (celle du lecteur QR) |

Tout se passe dans ton navigateur : la page n'envoie rien toute seule, et tu
vois le rapport avant de l'envoyer.

### Sans la page : core5_log.py

Le paquet contient le même outil pour le terminal. Il trouve la Tab5 tout
seul, la redémarre, enregistre 2 minutes (`-s 300` pour 5) et range le
journal dans `core5-logs` dans ton dossier personnel, avec un résumé : les
démarrages, les problèmes, la mémoire et, pour un long enregistrement, sa
tendance (« steady » quand rien ne fuit). Pour enregistrer une mise à jour,
lance-le **avant** de toucher INSTALLER.

<!-- os -->
<details><summary>🪟 Windows · PowerShell</summary>

```powershell
py -m pip install pyserial          # une fois
py core5_log.py -p COM3             # 2 minutes (-s 300 pour 5)
py core5_log.py -p COM3 --sd        # puis ENVOYER PAR USB sur la Tab5
```

</details>
<details><summary>🍎 macOS · Terminal</summary>

```sh
python3 -m venv ~/core5-venv && ~/core5-venv/bin/pip install pyserial   # une fois
~/core5-venv/bin/python3 core5_log.py -p /dev/cu.usbmodem1101 # 2 minutes (-s 300 pour 5)
~/core5-venv/bin/python3 core5_log.py -p /dev/cu.usbmodem1101 --sd # puis ENVOYER PAR USB sur la Tab5
```

</details>
<details><summary>🐧 Linux · bash / fish</summary>

```sh
sudo pacman -S python-pyserial      # Debian, Ubuntu : sudo apt install python3-serial
python3 core5_log.py                # 2 minutes (-s 300 pour 5)
python3 core5_log.py --sd           # puis ENVOYER PAR USB sur la Tab5
```

</details>
<!-- /os -->

`core5_log.py --sd`, puis **ENVOYER PAR USB** sur la Tab5, copie les journaux
de la microSD (ou de la mémoire de la Tab5) dans `~/core5-logs/sd_<date>/`
sans retirer la carte. Ensuite,
**EFFACER LES JOURNAUX ENVOYÉS** sur la Tab5, puis **CONFIRMER**, retire
exactement les fichiers envoyés. Joins les fichiers à un
[signalement sur GitHub](https://github.com/Pierre747/Core5/issues).

## Dépannage

**La pastille dit AUCUN MODULE.**
- Compagnon USB : il doit avoir le firmware **USB**
  ([flasheur MeshCore](https://flasher.meshcore.io)) et être sur le port
  **USB-A** ; Options › Radio LoRa › Module radio dit ce que le port USB a vu.
- Compagnon Bluetooth : il ne doit être connecté à aucun téléphone ; touche
  **RECHERCHER** près de lui.
- Unit C6L : dans le port Grove, en mode Grove, avec un firmware MeshCore
  compagnon ([flasheur web](https://pierre747.github.io/meshcore-m5stack-unit-c6l/)).

**Aucun compagnon Bluetooth trouvé.** Le plus souvent, un téléphone y est
encore connecté : un compagnon connecté ne se montre plus. Vérifie aussi son
firmware (**Bluetooth Companion**), puis rapproche-le.

**Personne ne reçoit mes messages.** Tous les nœuds doivent avoir les mêmes
réglages LoRa (Options › Radio LoRa). Annonce-toi (appui long pour le flood)
et regarde le bruit dans le relevé radio.

**La radio ne reçoit presque plus rien** (compagnon USB). Regarde le bruit de
fond dans Options › Radio LoRa › Relevé radio : au-dessus de −100 dBm, quelque
chose brouille. Le premier suspect est **le câble** : un câble à LED ou à
afficheur entre la Tab5 et le compagnon peut brouiller la radio (issue #9).
Prends un câble de données simple, et éloigne un peu l'antenne de la Tab5.

**Pas de carte.** Sans Wi-Fi, seules les tuiles déjà dans le cache ou sur la
carte s'affichent. Le réglage rapide *Hors ligne* bloque toute requête
Internet.

**Pas de position GPS.** Module GPS V2 : vérifie les interrupteurs **2 et 7**
sur ON (les autres sur OFF) et monte le module Tab5 éteinte. Unit GPS sur le
port Grove : la radio ne doit pas être en mode GROVE ([le port
Grove](#les-autres-gps-m5stack-à-partir-de-la-0951)). Le journal série dit
`GPS found on …` quand le GPS est entendu. Laisse ensuite le premier point
arriver dehors ou près d'une fenêtre.

**Un nom de contact affiche un trou.** C'est un caractère qu'aucune police de
CORE5 ne sait encore dessiner (étoile, lettre décorative, alphabet non latin).
Depuis la 1.0.1, le journal série le dit, chaque caractère une fois :
`text: no glyph for 2605 1D4D0` (codes Unicode en hexadécimal). Joins ce
journal à un signalement pour qu'on l'ajoute. Le trou peut se voir comme un
rectangle vide. Un nom aux octets abîmés par l'appareil qui l'a envoyé
s'affiche aussi avec un rectangle : depuis la 1.0.2, le journal le note
`FFFD`.

**La mémoire interne de la Tab5 est presque pleine.** Depuis la 1.0.1, quand
elle l'est à plus de moitié, le journal série détaille au démarrage ce qui la
prend, dossier par dossier, même avec une microSD (à partir de la 1.0.2) : lignes
`internal storage: …`, et la place qu'aucun fichier n'occupe. Joins ce journal
à un signalement.

Depuis la 1.0.3, CORE5 répare tout seul au démarrage une mémoire interne où
plus de 1 Mo est pris par des morceaux qu'aucun fichier n'utilise (laissés par
des coupures pendant une écriture) : il garde les fichiers en mémoire, les
copie d'abord sur la microSD s'il y en a une (`core5/backup/internal-repair`),
reformate la mémoire interne et remet les fichiers. Les tuiles de carte gardées
là ne sont pas remises : elles reviennent d'Internet. Le journal le dit
(`internal storage repaired: …`). Sans microSD, la réparation se fait aussi.

**La langue n'a pas changé.** Elle s'applique après **REDÉMARRER**. Si la page
dit que le pack est plus ancien que le firmware, fais **METTRE À JOUR**.

**INSTALLER refuse la mise à jour (signature).** Le fichier téléchargé n'est
pas signé par la même clé que la version en cours, ou il est abîmé : rien n'a
changé. Une Tab5 flashée avec une version compilée soi-même (non signée)
n'accepte aucune mise à jour par le Wi-Fi : reflashe la version de la Release
par USB.

**La Tab5 est revenue à l'ancienne version.** La nouvelle n'a pas atteint les
écrans : la Tab5 est revenue à la précédente, comme prévu. Le journal série le
dit ; joins-le à un signalement.

**La Tab5 redémarre toute seule et affiche « Alimentation trop faible ».**
Son alimentation a chuté (une chute de tension) : le journal indique
`start: BROWN-OUT`. Ça arrive surtout sans la batterie, sur le port USB d'un
ordinateur ou un petit adaptateur USB-A, quand le Wi-Fi, la radio USB et
l'écran tirent en même temps. Utilise une alimentation 5 V 3 A sur l'USB-C, ou
mets la batterie. Depuis la 1.1.1, la charge rapide reste coupée tant qu'une
vraie batterie n'a pas été vue pendant une minute (`quick charge allowed` dans
le journal), et le bandeau après une chute de tension ne sonne plus : les deux
demandent moins à une alimentation faible. Depuis la 1.1.3, la session qui
suit une chute de tension démarre en douceur : écran au plus à 30 % (bouger
la luminosité lève la limite) et Wi-Fi une fois la radio prête ; après deux
chutes de suite (depuis la 1.1.5, un redémarrage par l'USB pendant les chutes
compte : un port d'ordinateur trop faible lâche la liaison USB d'abord ; depuis
la 1.1.6, aussi un redémarrage par l'USB dans les 30 premières secondes), le
Wi-Fi reste coupé jusqu'à ce que tu l'allumes dans les
Options (un compagnon Bluetooth, qui passe par la puce Wi-Fi, attend avec
lui). Les chutes de tension ne remettent plus tes réglages ni le programme
précédent. Ça marche sans carte microSD.

**Tout l'écran devient cyan un instant.** Depuis la 1.1.2, le journal série
note ce que l'écran et sa liaison ont vécu à ce moment-là : `panel: no frame
for …`, `panel link (MIPI-DSI) errors …`, avec l'heure. Enregistre un journal
avec `core5_log.py --no-reset` jusqu'à ce que ça arrive, note l'heure et
joins-le à un signalement. Ça marche sans carte microSD.

**Autre chose.** [Signale-le](#signaler-un-problème) : ça prend deux minutes,
et le rapport dit ce qui s'est mal passé.

## Limites connues

- Un seul compagnon Bluetooth à la fois (jusqu'à quatre restent associés).
- Un émoji composé de plusieurs (une famille, un métier, un ton de peau)
  montre ses parties côte à côte ; les alphabets non latins (cyrillique,
  grec, arabe, asiatiques…) ne s'affichent pas.
- Les cartes à puce USB-série (CP210x, CH34x, FTDI) ne sont pas encore
  vérifiées sur une vraie carte ; la puce Prolific PL2303 n'est pas prise en
  charge.
- 10 conversations au plus (canaux, messages directs et rooms ensemble) ;
  500 nœuds ; 200 messages par conversation.
- L'effacement d'urgence supprime les fichiers sans les écraser, et garde les
  canaux de la radio.
- Le module Wi-Fi ESP32-C6 de la Tab5 n'est jamais mis à jour par CORE5 : le
  journal série affiche au démarrage un avertissement de version
  (`major version mismatch`), attendu.
- Le **Tab5 Keyboard** de M5Stack (A164), qui se clipse sur le port latéral
  Ext.Port1, n'est pas encore pris en charge : prévu dès qu'il pourra être
  essayé sur une vraie Tab5. Les autres claviers et souris (USB ou
  Bluetooth) ne sont pas prévus.
- Une Tab5 en version antérieure à la 0.9.20 s'installe une fois par USB
  (image complète) : la mémoire a été réorganisée.
- Construit pour les ESP32-P4 de révision 1.x (`esptool` l'affiche) ; une
  puce de révision 3.x demande une recompilation (voir plus bas).

## Pour les développeurs

CORE5 est écrit en C99 avec [LVGL](https://lvgl.io). Les écrans
(`src/ui/`) et l'application (`src/app/`) sont les mêmes dans le simulateur
sur ordinateur et sur la Tab5 ; seul ce qui touche la carte électronique vit
dans `firmware/main/tab5_*.c`. Règles : [AGENTS.md](AGENTS.md) ; limites
matérielles auxquelles confronter chaque proposition :
[CONTRAINTES_TAB5.md](docs/CONTRAINTES_TAB5.md) ; notes techniques :
[FIRMWARE_TAB5.md](docs/FIRMWARE_TAB5.md).

### Récupérer les sources

<!-- os -->
<details><summary>🪟 Windows · PowerShell</summary>

```powershell
git clone --recursive https://github.com/Pierre747/Core5.git
cd Core5; git checkout dev/core5
```

</details>
<details><summary>🍎 macOS · Terminal</summary>

```sh
git clone --recursive https://github.com/Pierre747/Core5.git
cd Core5 && git checkout dev/core5
```

</details>
<details><summary>🐧 Linux · bash / fish</summary>

```sh
git clone --recursive https://github.com/Pierre747/Core5.git
cd Core5 && git checkout dev/core5
```

</details>
<!-- /os -->

Les sous-modules `lvgl/` et `FreeRTOS/` doivent être aux révisions
enregistrées (`git submodule update --init --recursive`). Les polices
générées sont dans le dépôt.

### Le simulateur

Il faut un compilateur C, CMake, make ou Ninja, et SDL2 avec ses en-têtes.
Validé sous CachyOS Linux.

<!-- os -->
<details><summary>🪟 Windows · PowerShell</summary>

```powershell
wsl --install -d Ubuntu     # une fois, puis redémarre Windows
wsl                         # puis, dans Ubuntu, les commandes de l'onglet Linux
```

Le simulateur a besoin d'outils Linux : sous Windows, il tourne dans WSL (Linux dans Windows), avec les commandes de l'onglet Linux (Debian, Ubuntu).

</details>
<details><summary>🍎 macOS · Terminal</summary>

```sh
brew install cmake sdl2
cmake -S . -B build
cmake --build build -j 4
ctest --test-dir build --output-on-failure
./bin/main
```

Pas encore essayé sur macOS : dis-nous si quelque chose coince.

</details>
<details><summary>🐧 Linux · bash / fish</summary>

```sh
sudo pacman -S --needed base-devel cmake sdl2    # Debian, Ubuntu : sudo apt install build-essential cmake libsdl2-dev
cmake -S . -B build
cmake --build build -j 4
ctest --test-dir build --output-on-failure
./bin/main
```

</details>
<!-- /os -->

Dans VS Code : ouvre `simulator.code-workspace`, choisis **Debug LVGL demo
with gdb**, appuie sur **F5**. La résolution logique est toujours
1280 × 720 ; `MESHCORE_SIMULATOR_ZOOM=0.75 ./bin/main` donne une fenêtre plus
petite et `MESHCORE_SIMULATOR_SIZE=320x480 ./bin/main` la mise en page
compacte.

<details>
<summary>Souris et clavier dans le simulateur</summary>

- La **molette** (ou deux doigts sur un pavé tactile) fait défiler la zone
  sous le pointeur ; sur la carte, elle zoome. Maj + molette : défilement
  horizontal.
- Le **clic gauche maintenu et glissé** fait défiler comme un doigt ; la
  barre de défilement se saisit.
- **Échap** ferme le panneau, le menu ou l'éditeur du dessus ; un clic en
  dehors aussi.
- Le clavier de l'ordinateur écrit dans le champ ouvert, avec Ctrl+V / C /
  X / A et le presse-papiers du système. Les champs sensibles sont masqués,
  avec un œil.
- **F2** et **F3** : accusés perdus et QR code de démonstration.
- `MESHCORE_MAP_DEBUG=1 ./bin/main` suit chaque étape de la carte, sans
  jamais écrire une clé.

Le simulateur utilise des données de maillage inventées ; la Tab5 jamais.
</details>

### Tests

76 tests : modèle et protocole compagnon, historique, stockage, cartes,
chemins, Bluetooth, chaque écran en 1280 × 720 et 320 × 480.
AddressSanitizer et UndefinedBehaviorSanitizer tournent dans un dossier de
construction à part :

<!-- os -->
<details><summary>🪟 Windows · PowerShell</summary>

```powershell
wsl    # puis, dans Ubuntu, les commandes de l'onglet Linux
```

</details>
<details><summary>🍎 macOS · Terminal</summary>

```sh
cmake -S . -B build/sanitizers -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DLV_BUILD_CONF_PATH=tests/lv_conf_sanitizers.h \
  '-DCMAKE_C_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' \
  '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' \
  '-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined'
cmake --build build/sanitizers -j 4
ctest --test-dir build/sanitizers --output-on-failure
```

</details>
<details><summary>🐧 Linux · bash / fish</summary>

```sh
cmake -S . -B build/sanitizers -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DLV_BUILD_CONF_PATH=tests/lv_conf_sanitizers.h \
  '-DCMAKE_C_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' \
  '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' \
  '-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined'
cmake --build build/sanitizers -j 4
ctest --test-dir build/sanitizers --output-on-failure
```

</details>
<!-- /os -->

### Les images de cette documentation

Elles sont dessinées par le code même de CORE5, réglé comme sur la Tab5 (sans
balayage ni animation continue), avec le maillage inventé du simulateur.
`build/tests/capture_docs` enregistre chaque écran et chaque animation, puis
`scripts/docs_images.py` en fait les images **WebP** et les **WebP animés**
de `docs/images/` :

<!-- os -->
<details><summary>🪟 Windows · PowerShell</summary>

```powershell
wsl    # puis, dans Ubuntu, les commandes de l'onglet Linux
```

</details>
<details><summary>🍎 macOS · Terminal</summary>

```sh
cmake --build build --target capture_docs
build/tests/capture_docs /tmp/core5-docs/fr
CORE5_TEST_LANG=en build/tests/capture_docs /tmp/core5-docs/en
python3 scripts/docs_images.py /tmp/core5-docs
```

</details>
<details><summary>🐧 Linux · bash / fish</summary>

```sh
cmake --build build --target capture_docs
SDL_VIDEODRIVER=dummy build/tests/capture_docs /tmp/core5-docs/fr
CORE5_TEST_LANG=en SDL_VIDEODRIVER=dummy build/tests/capture_docs /tmp/core5-docs/en
python3 scripts/docs_images.py /tmp/core5-docs
```

</details>
<!-- /os -->

Le bandeau et les boutons animés du README viennent de
`scripts/build_readme_hero.py`.

### Le firmware

ESP-IDF **v5.5.6** :

<!-- os -->
<details><summary>🪟 Windows · PowerShell</summary>

```powershell
mkdir $HOME\esp; cd $HOME\esp
git clone -b v5.5.6 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf; .\install.ps1 esp32p4
. $HOME\esp\esp-idf\export.ps1      # dans chaque nouveau PowerShell
```

Il faut Git et Python ; sinon, l'installateur d'Espressif (ESP-IDF Installation Manager) fait tout, version 5.5.6.

</details>
<details><summary>🍎 macOS · Terminal</summary>

```sh
brew install cmake ninja dfu-util ccache python3
mkdir -p ~/esp && cd ~/esp
git clone -b v5.5.6 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf && ./install.sh esp32p4
. ~/esp/esp-idf/export.sh          # dans chaque nouveau terminal
```

</details>
<details><summary>🐧 Linux · bash / fish</summary>

```sh
sudo pacman -S --needed git wget flex bison gperf python cmake ninja ccache dfu-util libusb
mkdir -p ~/esp && cd ~/esp
git clone -b v5.5.6 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf && ./install.sh esp32p4
. ~/esp/esp-idf/export.sh          # dans chaque nouveau terminal (export.fish avec Fish)
```

Debian, Ubuntu : `sudo apt install git wget flex bison gperf python3 python3-venv cmake ninja-build ccache libffi-dev libssl-dev dfu-util libusb-1.0-0`.

</details>
<!-- /os -->

Compiler et flasher :

<!-- os -->
<details><summary>🪟 Windows · PowerShell</summary>

```powershell
cd firmware
idf.py set-target esp32p4          # la première fois seulement
idf.py build
idf.py -p COM3 flash monitor
```

</details>
<details><summary>🍎 macOS · Terminal</summary>

```sh
cd firmware
idf.py set-target esp32p4          # la première fois seulement
idf.py build
idf.py -p /dev/cu.usbmodem1101 flash monitor
```

</details>
<details><summary>🐧 Linux · bash / fish</summary>

```sh
cd firmware
idf.py set-target esp32p4          # la première fois seulement
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

</details>
<!-- /os -->

La première compilation télécharge les pilotes d'écran, de tactile et du
Wi-Fi ; hors ligne, voir « Construction hors ligne » dans
[FIRMWARE_TAB5.md](docs/FIRMWARE_TAB5.md). Pour une puce de révision 3.x,
mets `CONFIG_ESP32P4_SELECTS_REV_LESS_V3=n` dans
`firmware/sdkconfig.defaults`, supprime `firmware/sdkconfig` et recompile.

Un paquet de version contient `bootloader/bootloader.bin`,
`partition_table/partition-table.bin`, `ota_data_initial.bin`,
`core5_tab5.bin`, `flash_args`, l'image complète (`…-complet.bin`),
`lang/*.lang`, `core5_log.py` et leurs `SHA256SUMS`. La version affichée au
démarrage est celle du commit Git : compiler après le commit.

**Signature.** La compilation produit un programme **non signé** : la clé
privée RSA-3072 reste sur l'ordinateur de la personne qui publie, jamais dans
le dépôt ni sur la machine de compilation. `scripts/signer.fish` signe le
programme avec `espsecure sign-data --version 2`, vérifie la signature et
refait l'image complète. Aucun eFuse n'est touché (pas de secure boot
matériel) : la Tab5 accepte une mise à jour signée par la même clé que le
programme en cours. Un programme non signé fonctionne, mais refuse toute mise
à jour par le Wi-Fi. Table des partitions : `firmware/partitions.csv` (deux
places de 6 Mo, `ota_0` et `ota_1`, retour automatique à la précédente si la
nouvelle n'atteint pas les écrans).

### Langues et polices

Chaque texte du code est en anglais américain, par `_("…")` (ou `N_("…")`
dans une table). Un pack, `lang/<code>.lang`, a un en-tête (`@code`,
`@name`, `@decimal`, `@date`, `@version`, et `@plural none` pour une langue
sans « s » du pluriel, le chinois) et des paires `msgid` / `msgstr` ;
les conversions printf doivent rester les mêmes, dans le même ordre. Les
packs français, espagnol, allemand et chinois sont aussi dans le firmware
(`tools/i18n/embed.py`).
`python3 tools/i18n/check.py` liste ce qui manque à chaque pack. Quand une
version ajoute des textes, relève `MESHCORE_CORE5_TEXTS_VERSION` dans
`src/app/meshcore_version.h`.

Les polices se choisissent dans `src/ui/meshcore_typography.c` seulement ;
`src/ui/fonts/` est généré par les outils de `tools/fonts/` (`generate.py`,
`supplement.py` pour les lettres accentuées, `large.py` pour le grand
texte, `cjk.py` pour les caractères chinois de `lang/zh.lang`), jamais modifié
à la main. Les couleurs passent toutes par `src/ui/meshcore_theme.c` : chaque
fichier de `src/ui` qui écrit `lv_color_hex()` inclut `meshcore_theme.h`
(le test `meshcore_theme_everywhere` le vérifie) ; les émojis viennent de
`tools/emoji/generate.py` ([sources et licences](assets/fonts/README.md)).

### Cette documentation

`DOCUMENTATION.md` et `DOCUMENTATION.fr.md` en sont la source : garder les
deux langues avec les mêmes sections, dans le même ordre.
`python3 scripts/build_docs_page.py` en fait le site (`site/documentation/`),
avec ses thèmes clair et sombre et le sélecteur Windows / macOS / Linux au
lieu des blocs repliés ; le workflow Pages le fait à chaque envoi sur `main`.
Les images sont en WebP, les animations en WebP animé.

## Contribuer

- Partir d'une branche issue de `dev/core5` ; `main` n'est jamais modifiée
  directement.
- Un changement à la fois, avec ses tests, sans nouvel avertissement, tests
  verts dans les deux constructions.
- Noter le changement dans [CHANGELOG.fr.md](CHANGELOG.fr.md) et
  [CHANGELOG.md](CHANGELOG.md), et mettre à jour cette documentation dans les
  deux langues.
- Tout reste compatible avec le protocole compagnon MeshCore.
- Aucune clé, aucun mot de passe ni aucune position dans les journaux, même
  en partie.

## Crédits et licence

- Code original de CORE5 : **MIT** ([LICENSE](LICENSE)). Le copyright 2026
  est attribué collectivement à « MeshCore T5 contributors » ; cette
  attribution ne désigne pas une organisation juridique.
- Le port du simulateur vient de
  [lvgl/lv_port_pc_vscode](https://github.com/lvgl/lv_port_pc_vscode) et
  garde sa [notice MIT](licence.txt).
- LVGL, FreeRTOS, ESP-IDF, SDL et les autres composants tiers gardent leurs
  licences propres. Les TTF **et les ressources C dérivées** d'Oxanium,
  Rajdhani, D-DIN, Liberation et Noto Color Emoji (les émojis) restent sous
  **SIL Open Font License 1.1** et ne sont pas relicenciées sous MIT ([THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).
- [MeshCore](https://github.com/meshcore-dev/MeshCore), le maillage LoRa
  ouvert avec lequel CORE5 dialogue. Données cartographiques © contributeurs
  OpenStreetMap ; tuiles CARTO et Geoapify selon leurs propres conditions.
- Les photos du Unit C6L et du module GPS sont celles de M5Stack ; celle de
  l'antenne, celle de son vendeur ; celle de l'adaptateur SMA, celle de son vendeur (BEVOTOP) ; celle du montage, celle de Pierre.
- Le style du site de documentation vient du
  [flasheur web MeshCore C6L](https://pierre747.github.io/meshcore-m5stack-unit-c6l/),
  icônes [Lucide](https://lucide.dev) (ISC).

<sub>Projet communautaire indépendant, non affilié à MeshCore, M5Stack ni
Espressif.</sub>
