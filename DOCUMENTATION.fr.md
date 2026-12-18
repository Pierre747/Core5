# Documentation de CORE5

*[English version](DOCUMENTATION.md)*

Tout sur CORE5, le terminal MeshCore autonome pour la M5Stack Tab5 : ce qu'il
te faut, l'installation, chaque écran, tes données, le dépannage et la
compilation depuis les sources. Cette page décrit **CORE5 0.9.36** ; ce qui a
changé à chaque version est dans le [journal des versions](CHANGELOG.fr.md).
Les noms des boutons sont ceux de l'interface en français (pack français
installé).

> [!NOTE]
> CORE5 est en **bêta**. Il tourne tous les jours sur une vraie Tab5 avec un
> Unit C6L ; la 0.9.20 a été la première Release publique.

> [!TIP]
> Un souci ? [Signale-le](#signaler-un-problème) en deux minutes depuis ton
> navigateur : seules les erreurs sont gardées, et c'est toi qui envoies le
> rapport.

## Ce qu'il te faut

| Besoin | Quoi |
| --- | --- |
| **Indispensable** | Une **M5Stack Tab5** (ESP32-P4). Ses trois écrans sont reconnus : ILI9881C + GT911, ST7123 et ST7121 |
| **Indispensable** | **Ta radio MeshCore**, au choix : un **compagnon MeshCore** (RAK, Heltec, LilyGO, Seeed…) en firmware **compagnon USB** sur le **port USB-A** de la Tab5, ou un **M5Stack Unit C6L** sur le **port Grove** (firmware compagnon en mode Grove, 115 200 bauds). Essayé avec MeshCore 1.19 |
| **Indispensable** | Un ordinateur avec Python 3 et un câble USB-C **de données**, pour flasher |
| Facultatif | Une carte **microSD** (FAT32) : tuiles de carte, journaux, et copie de référence des réglages et de l'historique. Sans carte, tout sauf les tuiles est gardé dans la mémoire de la Tab5 |
| Facultatif | Un **M5Stack GPS v2.1** sur le M5-Bus : interrupteurs **2 et 7 sur ON**, tous les autres sur OFF ; à monter Tab5 éteinte |
| Facultatif | Un réseau **Wi-Fi** : tuiles de carte, heure réseau, packs de langue, vérification des mises à jour |

> [!IMPORTANT]
> **Pas besoin de Unit C6L.** La plupart des gens ont déjà un compagnon
> MeshCore : il suffit de le flasher en **firmware compagnon USB** et de le
> brancher sur le port USB-A ([Préparer un compagnon USB](#préparer-un-compagnon-usb)).
> Cartes à USB natif (nRF52840, ESP32-S3… ; vérifié : Heltec Mesh Node T096)
> et, depuis la 0.9.35, cartes à puce USB-série (CP210x, CH340/CH9102, FTDI ;
> en essai). Depuis la 0.9.36, les compagnons **Bluetooth** aussi (en essai,
> [Associer un compagnon Bluetooth](#ou--associer-un-compagnon-bluetooth)).
> Pas encore : la puce Prolific PL2303, les radios câblées à la main. La Tab5 dit quand le
> matériel branché ne peut pas marcher.

CORE5 est le client : il remplace l'application du téléphone, et ta radio
fait le travail LoRa. CORE5 ne lui parle que par des commandes officielles du
protocole compagnon MeshCore : il reste compatible avec tous les appareils et
toutes les applications MeshCore.

### Préparer un compagnon USB

> [!IMPORTANT]
> **Un compagnon USB se branche obligatoirement sur le port USB-A de la
> Tab5**, quel qu'il soit. Le port USB-C ne fournit pas de courant et reste
> réservé à la charge, à M5Burner et au journal série : un compagnon branché
> là n'est pas vu.

1. Ouvre le [flasheur MeshCore](https://flasher.meshcore.io) dans Chrome,
   Edge ou Opera sur un ordinateur, choisis ta carte et le firmware
   **USB Serial Companion** (*companion radio USB*), puis flashe. Le
   firmware compagnon **Bluetooth** ne répond pas par l'USB ; un firmware
   **répéteur** non plus.
2. Branche la carte sur le port **USB-A** de la Tab5 avec un câble de
   données (la Tab5 l'alimente). Le port USB-C de la Tab5 reste libre pour
   l'ordinateur et `core5_log.py` ; une carte branchée là n'est pas
   alimentée.
3. C'est tout : en **AUTOMATIQUE** (le réglage par défaut), CORE5 la trouve.
   Au premier démarrage, l'assistant de mise en route te montre ce qui
   répond (étape **Ta radio MeshCore**). Ensuite : Options › **Radio LoRa** ›
   **Module radio** › Connexion : **AUTOMATIQUE**, **USB** ou **GROVE** ; la
   ligne en dessous dit quelle radio répond, et par où.

**Quelles cartes ?**
- **USB natif** : nRF52840 (Heltec T096 vérifiée, RAK4631, T-Echo, T114,
  Xiao nRF52…), ESP32-S3/C3/C6 qui utilisent leur propre USB, RP2040.
- **Puce USB-série** (depuis la 0.9.35, en essai) : **CP210x** (Heltec V2/V3,
  anciens T-Beam…), **CH340/CH341** et **CH9102/CH343** (T-Beam récents…),
  **FTDI**. CORE5 règle la puce à 115 200 bauds et laisse ses lignes DTR et
  RTS au repos, pour que l'ESP32 derrière ne redémarre pas quand la Tab5
  l'ouvre. Le journal série le dit : `usb-radio: CP210x chip set to 115200
  bauds 8N1`.

**Matériel non compatible.** La Tab5 le dit elle-même, en bandeau (même en
Ne pas déranger ; un toucher ouvre Options › Radio LoRa) et sous Connexion,
avec l'identifiant USB de l'appareil :
- un appareil qui n'est pas un port série (clavier, clé USB, hub…), au bout
  de 3 s ;
- une carte à puce Prolific PL2303, après deux essais (7 s) ;
- une carte qui ne répond pas en compagnon MeshCore (firmware Bluetooth,
  répéteur, autre firmware), après cinq essais (15 s) : le message rappelle
  le flasheur MeshCore.

Si rien ne répond, [envoie un signalement](#signaler-un-problème) : le
journal série dit ce que le port USB a vu (`usb-radio: …`).

### Ou : associer un compagnon Bluetooth

Depuis la 0.9.36, en essai. Tous les compagnons MeshCore en **firmware
compagnon Bluetooth** parlent la même langue, quelle que soit la carte : une
seule association marche pour tous.

1. Flashe ton compagnon en firmware **Bluetooth Companion** ([flasheur
   MeshCore](https://flasher.meshcore.io)). Il ne doit pas être connecté à
   un téléphone en même temps : un compagnon ne parle qu'à une application.
2. Options › **Radio LoRa** › **Module radio** › Connexion : **BLUETOOTH**
   (ou, au premier démarrage, l'étape **Ta radio MeshCore** de l'assistant).
3. La recherche (8 s) démarre toute seule dès que BLUETOOTH est choisi
   (depuis la 0.9.37) ; **RECHERCHER** la relance. Les compagnons trouvés
   s'affichent avec leur signal : touche le tien. Si le tien n'y est pas
   mais figure dans **Autres appareils à proximité**, touche-le aussi :
   CORE5 vérifie à la connexion que c'est bien un compagnon MeshCore.
4. Tape son **PIN** : **123456** par défaut sur les cartes sans écran, ou
   celui affiché sur son écran. La Tab5 s'associe, puis s'y reconnecte
   seule à chaque démarrage, sans redemander le PIN. **ANNULER** (sous le
   pavé, et pendant l'appairage) arrête tout ; quitter la page aussi.

**OUBLIER** retire l'association. En **AUTOMATIQUE**, un compagnon
associé passe après l'USB et avant le port Grove.

Depuis la 0.9.40 : jusqu'à **quatre compagnons** restent associés ; ceux
d'avant sont listés sous « Autres compagnons déjà associés », un appui
passe de l'un à l'autre sans PIN. L'**icône Bluetooth** à droite de l'heure
est lavande quand le compagnon répond, ambre sinon ; un bandeau prévient
s'il est perdu puis revenu. La **pastille RADIO** de l'accueil change de
mode en un geste. Options › Radio LoRa donne la **batterie de la radio**.
Depuis la 0.9.41 : un appui sur l'icône Bluetooth ouvre directement la
fenêtre RADIO, et la ligne du compagnon donne son **signal** (ex. « signal
-61 dBm ») ; sous -90 dBm, elle conseille de le rapprocher.

Le Bluetooth de la Tab5 est celui de son ESP32-C6 (le module Wi-Fi) : il
démarre en une seconde environ une fois le Wi-Fi prêt, et seulement si on
s'en sert. Une recherche demandée pendant qu'il démarre part dès qu'il est
prêt. **Aucun compagnon trouvé ?** Le plus souvent, un téléphone y est
encore connecté : un compagnon connecté ne se montre plus. Le journal série
dit ce qui se passe et liste chaque appareil vu : `ble-radio: …`.

### Ou : préparer le Unit C6L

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

**Deux radios à la fois.** En AUTOMATIQUE, une radio sur le port USB-A
passe devant et le port Grove n'est plus suivi. Rien ne s'abîme, mais la
radio restée sur le Grove reste allumée avec sa propre identité MeshCore :
ses messages ne s'affichent plus. Depuis la 0.9.28, la Tab5 lui demande
toutes les 10 s si elle est encore là (rien ne part sur les ondes ; depuis
la 0.9.29, seule sa réponse exacte compte : un port Grove vide ne déclenche
plus l'alerte) et
affiche **Deux radios branchées … Débranche-la** en bandeau et dans
Options › Radio LoRa › Module radio, jusqu'à ce qu'elle soit débranchée.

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
  <a href="https://burner.m5stack.com/KJ5AVE"><img src="docs/readme/button-burner-fr.svg" alt="Installer CORE5 avec M5Burner" width="440"></a>
</p>

1. Prépare ta radio : un compagnon MeshCore en firmware **compagnon USB**
   sur le port USB-A ([Préparer un compagnon USB](#préparer-un-compagnon-usb)),
   ou le **Unit C6L** en mode **Grove** sur le port Grove
   ([Ou : préparer le Unit C6L](#ou--préparer-le-unit-c6l)).
2. Installe [M5Burner](https://docs.m5stack.com/en/download) (Windows,
   macOS, Linux) et branche la Tab5 à l'ordinateur avec un câble USB-C de
   données.
3. Ouvre [CORE5 sur M5Burner](https://burner.m5stack.com/KJ5AVE) (ou cherche CORE5 parmi les firmwares
   de la Tab5 dans l'application), choisis le port de la Tab5 et touche
   **Burn**.
4. La Tab5 redémarre sur CORE5 et son assistant de mise en route s'ouvre.
   C'est fini : les versions suivantes arrivent par le Wi-Fi.

#### Option 2 — Terminal (avancé)

Pour garder d'abord une copie du firmware d'usine, ou travailler hors ligne.
Ces commandes écrivent CORE5 sans effacer le reste de la mémoire ; les mises
à jour restent plus simples par le Wi-Fi.

1. Télécharge le dernier paquet depuis les
   [Releases](https://github.com/Pierre747/Core5/releases) et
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
   cd $HOME\Downloads\core5-tab5-0.9.36   # le dossier décompressé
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
   cd ~/Téléchargements/core5-tab5-0.9.36        # le dossier décompressé
   shasum -a 256 -c SHA256SUMS
   esptool --chip esp32p4 -p /dev/cu.usbmodem1101 -b 460800 write-flash @flash_args
   ```

   </details>
   <details><summary>🐧 Linux · bash / fish</summary>

   ```sh
   cd ~/Téléchargements/core5-tab5-0.9.36        # le dossier décompressé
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
CORE5 consulte les Releases GitHub 3 secondes après l'arrivée d'Internet
(Wi-Fi connecté), puis une fois par jour, selon ton choix dans Options ›
Mise à jour et à propos : **Rechercher les mises à jour automatiquement**
coupé, elle ne cherche jamais seule et n'affiche rien ; **Proposer aussi les
versions bêta** coupé, elle ne parle que des versions officielles. Rallumer
l'un des deux redemande à GitHub dans les secondes qui suivent. Quand une nouvelle version sort :
un bandeau une fois, et jusqu'à son installation, sur toutes les pages, une
**icône de mise à jour allumée avec une pastille rose** à côté de l'heure et
une **pastille rose sur Options**, même en Ne pas déranger (sans bruit).
Touche l'icône ou le bandeau : Options › Mise à jour et à propos s'ouvre.
Sur batterie, il faut au moins **20 %** pour installer (INSTALLER est grisé
en dessous et dit pourquoi) ; avec le câble USB-C branché, toujours.
Là, touche **INSTALLER**, puis **CONFIRMER** :

1. la Tab5 télécharge la nouvelle version par le Wi-Fi (une barre avance à
   chaque pourcent, le texte tous les 5 % ; jusqu'au redémarrage, l'écran
   reste allumé, sans écran de veille, mise en veille ni verrouillage) ;
2. elle vérifie sa **signature** : seule une version signée par la même clé
   que celle qui tourne est acceptée. Un fichier abîmé, modifié ou venu
   d'ailleurs est refusé et rien ne change ;
3. elle redémarre dessus. La nouvelle version démarre « à l'essai » : si elle
   n'atteint pas les écrans, la Tab5 revient toute seule à la précédente au
   redémarrage suivant. Après 30 s sans souci, elle est gardée.

La mise à jour s'écrit dans une deuxième place réservée de la mémoire : la
version en cours n'est jamais effacée pendant le téléchargement. Tes réglages,
tes clés et ton historique restent. INSTALLER est grisé en mode *Hors ligne*
ou sans Internet.

> [!WARNING]
> **Ne mets pas à jour avec M5Burner.** Il efface d'abord toute la mémoire :
> mots de passe Wi-Fi, code PIN et réglages gardés dans la Tab5 seraient
> perdus (ce qui est sur la microSD reste). Garde-le pour une première
> installation, ou pour repartir de zéro.

> [!IMPORTANT]
> **Passage à la 0.9.20 : une fois par USB, avec l'image complète.** La
> mémoire de la Tab5 est réorganisée (deux places pour le programme) :
> flashe `@flash_args` ou le `…-complet.bin`, pas `core5_tab5.bin` seul. Tes
> réglages, tes clés et ton historique restent. Ensuite, les versions
> suivantes s'installent depuis les Options.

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

Depuis la 0.9.31, un démarrage qui ne finit pas se répare seul, sans sortir
la microSD :

- un démarrage qui n'avance plus pendant 20 s redémarre tout seul ;
- après **deux** démarrages ratés de suite, les réglages du dernier
  démarrage réussi reviennent (ceux qui ont échoué restent dans
  `core5/config/prefs.bad.txt`), et le bandeau **Démarrage sécurisé** le
  dit ;
- après **quatre**, la Tab5 revient au programme précédent (la version
  d'avant la dernière mise à jour), une seule fois.

Un démarrage est réussi 30 s après l'écran « prêt », ou dès qu'on touche
REDÉMARRER dans les Options. Éteindre la Tab5 deux fois de suite avant ces
30 s compte aussi comme deux démarrages ratés : les réglages du dernier
démarrage réussi reviennent alors, sans dommage.

## Premier démarrage

![Écran de démarrage](docs/images/fr/boot-screen.png)

L'**écran de démarrage** liste chaque étape : écran, stockage, haut-parleur,
clés, module Wi-Fi, écrans, historique des messages, GPS et radio LoRa. Un
point **vert** : c'est fait ; **ambre** : la Tab5 continue sans (pas de
microSD, pas de GPS…) ; **violet** : en cours. Le Wi-Fi et la radio finissent
de démarrer en arrière-plan une fois l'Accueil affiché.

**Au tout premier démarrage**, un **assistant de mise en route** s'affiche
(refait en 0.9.41). Chaque écran a **PASSER** (on passe à l'écran suivant,
rien n'est envoyé) et **TOUT PASSER** (l'assistant se ferme) ; **RETOUR**
revient en arrière :

1. **Langue et horloge** : anglais, français ou espagnol (intégrés, sans
   microSD ni Wi-Fi) et l'heure sur **24 H** ou **12 H**.
2. **Ta radio MeshCore** : AUTOMATIQUE, COMPAGNON USB, COMPAGNON BLUETOOTH
   (recherche et PIN sur place) ou UNIT C6L (GROVE), avec ce qui répond, en
   direct.
3. **Wi-Fi** (facultatif) : les réseaux trouvés, du plus fort au plus
   faible. Un réseau sécurisé inconnu demande son mot de passe (le champ
   reste au-dessus du clavier ; **AUTRES RÉSEAUX** revient à la liste).
4. **Fuseau horaire**, seulement **sans Wi-Fi** : AUTOMATIQUE (suit la
   position de la Tab5) ou un fuseau de la liste. Avec le Wi-Fi, le fuseau
   suit la position approximative et cet écran n'apparaît pas.
5. **Ton nœud** : son nom et les réglages radio de ta région, envoyés
   ensemble à la radio. Ils attendent la radio ; sans elle, SUIVANT continue
   et les Options le feront plus tard.
6. **Code PIN** (facultatif).
7. **Prêt** : un récapitulatif, une ligne par écran ; **touche une ligne**
   pour revenir sur son écran. **COMMENCER** ferme l'assistant ; CORE5 ne
   redémarre que si la langue a changé.

Il ne revient plus, sauf si les réglages sont réinitialisés (Options ›
Stockage › RÉINITIALISER LES RÉGLAGES).

![Assistant de mise en route](docs/images/fr/setup.png)

Ensuite, dans cet ordre (ce que l'assistant a fait est déjà fait) :

1. **La radio.** La pastille en haut à droite de chaque page dit *MODULE
   CONNECTÉ* dès que ta radio répond (compagnon USB ou Unit C6L). CORE5 lit son nom, ses réglages
   LoRa, ses contacts et ses canaux.
2. **Ton nom.** Options › Profil et annonces : le nom que les autres voient.
3. **Les réglages LoRa.** Options › Radio LoRa › MODIFIER : choisis le
   préréglage MeshCore utilisé autour de toi, par exemple *EU/UK (Narrow)*.
   Tous les nœuds qui te parlent doivent avoir la même fréquence, la même
   bande passante, le même facteur d'étalement et le même taux de codage.
4. **Le Wi-Fi** (facultatif). Options › Wi-Fi : choisis ton réseau, tape le
   mot de passe. L'heure est alors prise sur le réseau pour la Tab5 et la
   radio.
5. **La langue** (facultatif). L'interface est en anglais américain ; le
   français et l'espagnol sont intégrés. Options › Keyboard and language ›
   Language : **Français** ou **Español**, puis **RESTART**. **UPDATE**
   récupère un pack plus récent sur la microSD (un pack sur la carte passe
   devant s'il est aussi récent que les textes du firmware, ou plus).
6. **Annonce-toi.** Contacts › **ADVERTISE** signale ta présence aux nœuds à
   portée (appui long : en flood, par les répéteurs).

## Se déplacer

![Accueil](docs/images/fr/home.png)

- Le **rail à gauche** passe de l'Accueil aux Messages, aux Contacts, à la
  Carte et aux Options.
- La **barre d'état** montre l'heure, le Wi-Fi et la batterie, une cloche
  barrée quand Ne pas déranger est actif et un nuage barré quand Hors ligne
  l'est.
- Les listes défilent au doigt. Un **appui long** ouvre d'autres actions
  (sur un message, une conversation ou un contact).
- Un **bandeau** annonce un nouveau message, un nouveau contact ou une
  nouvelle version ; le toucher y emmène.
- Le clavier a les lettres, les chiffres, les symboles (`?123`, puis `#+=`)
  et les émojis. Maj deux fois verrouille les majuscules.

L'**Accueil** montre les réglages LoRa en service (fréquence, SF, CR, BW),
un **radar** avec les 12 nœuds entendus le plus récemment à leur vrai cap
(nord en haut) et leur vraie distance depuis ta position, et le panneau
**réseau** : nœuds entendus depuis une heure, dernier signal, messages non
lus, ta dernière annonce et un bouton **ANNONCE**.

## Messages

![Messages](docs/images/fr/messages.png)

Trois cartes rangent les conversations : **CHANNELS** (canaux), **DM**
(messages directs) et **ROOMS**. Chacune dit combien de conversations elle
contient ; une **pastille rose** compte les messages non lus. **TOUT LU** les
efface.

**Chemin sur la carte** (0.9.41) : un appui long sur un message de canal que
tu as envoyé et qu'un répéteur a relayé propose **Chemin sur la carte**. La
carte s'ouvre sur le trajet : de ta position, en ambre, à chaque répéteur
qui a une position connue (numérotés, avec leur nom), la vue cadrée dessus.
Un répéteur inconnu garde son identifiant (ex. « B7 ») et compte dans le
titre (« Chemin : 4 répéteur(s), 3 sur la carte »). La croix **✕** efface le
trajet.

### Canaux

Des diffusions, sans accusé de réception. **+ CANAL** propose le canal
**Public** (ouvert à tous), un **canal #hashtag** (par son nom, lisible par
qui le connaît), **créer un canal privé** (une clé générée ici, à partager
par QR code) et **rejoindre un canal privé** (son nom et sa clé de
32 caractères, ou son QR code scanné avec la caméra de la Tab5).

Sous un message que tu as envoyé, CORE5 affiche combien de fois un répéteur
l'a relayé. Si aucun relais n'est entendu en 30 s, la bulle passe au rouge :
**appui long › RENVOYER**.

### Messages directs et rooms

Les messages directs ont un accusé de réception (deux coches). Sans accusé,
CORE5 renvoie tout seul jusqu'à 3 fois, la dernière en flood par les
répéteurs, puis attend que le contact soit entendu et réessaie. **Appui long
› RENVOYER** marche toujours.

Les **rooms** sont des serveurs de salon qui gardent l'historique ; CORE5
demande le mot de passe la première fois.

![Une conversation](docs/images/fr/conversation.png)

- Chaque conversation garde ses **200 derniers messages** : 50 affichés,
  **MESSAGES PLUS ANCIENS** en haut en ajoute 50. Ils reviennent après un
  redémarrage, déjà lus.
- **Appui long sur un message** : le renvoyer, ou le supprimer de cette Tab5
  (pas chez les autres).
- **Appui long sur une conversation** : supprimer son historique, ou retirer
  le canal.
- **10 conversations** au plus en tout. Le compteur à côté du champ dit
  combien de caractères il reste.

## Contacts

![Contacts](docs/images/fr/contacts.png)

- **DISCOVER** cherche les nœuds à portée directe ; **ADVERTISE** t'annonce
  (appui long : flood).
- Trois cartes : **CLIENTS** (compagnons et applications), **RÉPÉTEURS**,
  **ROOMS** ; les capteurs apparaissent dans la liste avec leur propre
  marque.
- **Recherche** par nom ou par début de clé (par exemple `C005`).
- **MON QR** montre ton contact en QR code ; **SCANNER** lit celui d'un
  autre.
- Jusqu'à 500 nœuds sont gardés ; la liste en montre 40 à la fois.

### La fiche d'un nœud

Touche un nœud pour ouvrir sa fiche.

![La fiche d'un nœud avec un trace-route](docs/images/fr/trace-route.png)

- Signal (RSSI, SNR), sauts, dernière annonce, position annoncée et
  distance.
- **AJOUTER AUX FAVORIS** : un favori n'est jamais retiré par le nettoyage
  des contacts inactifs.
- **TRACE-ROUTE** : suit la route que la radio connaît vers ce nœud, aller et
  retour, avec le SNR à chaque saut. Seuls les répéteurs relaient une trace.
- **SUR LA CARTE** (0.9.41, quand la route passe par des répéteurs) : la
  route sur la carte, jusqu'au nœud lui-même s'il annonce sa position.
- **DEMANDER LE STATUT** (répéteur : batterie, bruit, paquets, temps
  d'antenne, durée de fonctionnement) ou **DEMANDER LES MESURES** (capteur).
- **AJOUTER AUX CONTACTS** pour un nœud entendu mais que la radio ne garde
  pas.

## Carte

- Sans aucune clé, le fond est **OpenStreetMap sombre** (ou clair). Avec ta
  propre clé, **CARTO Dark Matter** ou **Geoapify** ; tes propres tuiles
  peuvent aller sur la microSD dans `core5/maps` ([notes sur les
  cartes](docs/MAPS.md)).
- Glisse pour déplacer, **pince** pour zoomer, **+** et **−**, la flèche pour
  revenir sur ta position.
- Les nœuds MeshCore apparaissent à la position qu'ils annoncent : disque =
  client, losange = répéteur, carré = room, triangle = capteur. Creux :
  entendu mais pas dans tes contacts ; estompé : pas de nouvelles depuis un
  jour. Touche-en un pour sa fiche.
- Ta position vient du **GPS**, d'une **position fixe** (Options › Position
  et carte), ou d'une **zone approximative** tirée de ton adresse Internet
  quand il n'y a ni l'un ni l'autre. Cette zone n'est jamais envoyée sur le
  maillage.
- Les tuiles sont gardées dans un cache sur la microSD ; Options › Stockage
  et sauvegardes › Contenu montre sa taille et le vide.

## Options

![Options](docs/images/fr/options.png)

En haut, les **réglages rapides** d'un seul appui : Wi-Fi, GPS, Vision
nocturne, Ne pas déranger et Hors ligne (plus aucune requête Internet).
Dessous, une tuile par page :

| Page | Ce qu'on y règle |
| --- | --- |
| Profil et annonces | nom, clé publique, annonce automatique, position dans les annonces |
| Radio LoRa | module radio (Grove ou USB), préréglage MeshCore, puissance, identifiants de chemin, relevé radio |
| Contacts | ajout automatique, nettoyage des contacts inactifs |
| Notifications | sons, volume, clic au toucher, Ne pas déranger (aussi programmé), alerte nouveau contact |
| Position et carte | GPS, position fixe, fond de carte, clés API, cache, position approximative |
| Wi-Fi | réseaux, mots de passe, vérification d'Internet |
| Date et heure | heure automatique ou manuelle, fuseau (automatique d'après la position) |
| Stockage et sauvegardes | contenu de la carte, nettoyages, sauvegardes, données de la microSD, réinitialisation |
| Écran et verrouillage | thème, rétroéclairage, **taille du texte**, **animations**, écran de veille, veille, verrouillage, code PIN, effacement d'urgence |
| Clavier et langue | QWERTY, AZERTY ou QWERTZ, 12 ou 24 h, packs de langue |
| Diagnostic | courbe de batterie, jauges de mémoire, appareil, journaux |
| Mise à jour et à propos | version, RECHERCHER une nouvelle version, vérification automatique |

![Stockage](docs/images/fr/storage.png)

**Stockage et sauvegardes › Contenu** montre ce que CORE5 garde, par type, et
la place libre. **VIDER** (cache de carte), **EFFACER** (journaux) et
**GARDER LA DERNIÈRE** (sauvegardes) demandent chacun **CONFIRMER**. Les
cartes permanentes, l'historique des messages et les réglages ne s'effacent
jamais d'ici.

**Taille du texte** (Écran et verrouillage › Affichage) : **NORMAL** ou
**GRAND**. Les grandes lettres sont dessinées nettes à leur taille, pas
agrandies ; le changement s'applique après un redémarrage (**REDÉMARRER**). Avant la
0.9.34, **GRAND** pouvait bloquer le démarrage (le démarrage sécurisé
remettait alors **NORMAL**) : c'est corrigé.

**Animations** (Écran et verrouillage › Affichage, depuis la 0.9.42,
activées par défaut) : des effets légers qui ne redessinent jamais l'écran
entier, car le Tab5 dessine tout au processeur (un écran complet prend
environ 0,3 s).
- **Démarrage** : l'écran s'allume en fondu ; l'anneau autour du losange
  CORE5 se remplit au fil des étapes ; l'Accueil apparaît après un court
  fondu au noir, qui cache son premier dessin.
- **Fermeture** (mise à jour, langue, REDÉMARRER) : un écran « CORE5
  redémarre… » puis un fondu au noir.
- **Bandeaux** (nouveau message, radio…) : ils glissent depuis le haut.

Les fondus sont faits par le rétroéclairage lui-même : ils ne coûtent rien
au dessin. Sans animations, tout apparaît d'un coup, comme avant.

**Code PIN** (Écran et verrouillage) : 4 à 6 chiffres, demandé au démarrage
et au déverrouillage. Après 5 erreurs, une attente qui double à chaque fois
(5 minutes au plus).

**Effacement d'urgence** (Écran et verrouillage, sous le code PIN) : maintiens
**MAINTENIR POUR TOUT EFFACER**, puis **EFFACER** sur l'écran « Tout effacer ? ».
Voir [Tes données et ta vie privée](#tes-données-et-ta-vie-privée).

![Diagnostic](docs/images/fr/diagnostics.png)

## Tes données et ta vie privée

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

- Les clés, les mots de passe Wi-Fi et l'historique sont chiffrés
  (AES-256-GCM) avec une clé tirée de la puce de cette Tab5 : la carte lue
  ailleurs ne montre rien.
- Le code PIN est gardé sous forme d'empreinte salée et étirée, jamais en
  clair.
- Aucune clé, aucun mot de passe ni aucune position n'apparaît dans les
  journaux, même en partie.
- CORE5 ne formate jamais la carte.

### Effacement d'urgence

Options › Écran et verrouillage › **MAINTENIR POUR TOUT EFFACER** (un appui
long), puis **EFFACER**. D'un coup, CORE5 :

1. retire tous les contacts et répéteurs gardés par **ta radio** ;
2. efface l'historique des messages, les positions entendues, les mots de
   passe Wi-Fi, les clés de carte, les sauvegardes, les journaux et le cache
   de carte, sur la microSD **et** dans la mémoire de la Tab5 ;
3. redémarre.

Les réglages, le code PIN, les packs de langue et les cartes permanentes
restent. Les canaux gardés par la radio aussi : retire un canal privé
depuis Messages si besoin.

![Effacement d'urgence](docs/images/fr/wipe.png)

> [!NOTE]
> Les fichiers sont supprimés, pas écrasés. Ce qui était chiffré
> (historique, clés, mots de passe Wi-Fi) reste illisible sans cette Tab5 de
> toute façon ; pour le reste, un outil de récupération pourrait encore
> retrouver des traces sur la microSD.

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
   (ou scanne le QR code d'Options › Diagnostic, sous les journaux)
   dans **Chrome, Edge ou Opera** (ils savent parler à un port série USB ;
   Firefox et Safari non). Ferme d'abord tout autre programme qui utilise le
   port.
2. Touche **CONNECTER** et choisis la Tab5 (*USB JTAG/serial debug unit*).
   Laisse *Redémarrer la Tab5 d'abord* coché : son démarrage fait partie du
   rapport.
3. Refais, sur la Tab5, ce qui ne va pas. Puis touche **ARRÊTER**.
4. Facultatif : pour ajouter les journaux de la microSD, pendant
   l'enregistrement, sur la Tab5 : Options › Diagnostic › **GÉNÉRER LES
   JOURNAUX**, puis **ENVOYER PAR USB**.
5. Écris en quelques mots ce qui s'est passé, relis le rapport, puis
   **TÉLÉCHARGER LE RAPPORT**, **COPIER**, ou **OUVRIR UN TICKET GITHUB**
   (prérempli ; joins le fichier téléchargé si le rapport a été coupé).

### Ce que le rapport garde, et ce qu'il ne fait jamais

| Gardé | Laissé de côté ou masqué |
| --- | --- |
| La version et le build du firmware, la raison du démarrage, l'écran | Toutes les lignes d'information : noms, réseaux, positions, messages |
| Les avertissements et les erreurs, comptés, un exemple de chaque | Les noms entre guillemets (réseaux Wi-Fi, nœuds), les adresses IP et MAC |
| Un rapport de plantage, s'il y en a un | Les longues suites hexadécimales (clés), les valeurs `key=` et `password=` |
| Les lignes de problème des journaux de la microSD | Les images (celle du lecteur QR) |

Tout se passe dans ton navigateur : la page n'envoie rien toute seule, et tu
vois le rapport avant de l'envoyer. De toute façon, CORE5 n'écrit jamais de
clé ni de mot de passe dans ses journaux.

### Sans la page : core5_log.py

Le paquet contient le même outil pour le terminal. Il trouve la Tab5 tout
seul, la redémarre, enregistre 2 minutes (`-s 300` pour 5) et range le
journal dans `core5-logs` dans ton dossier personnel, avec un résumé. Pour
enregistrer une mise à jour, lance-le **avant** de toucher INSTALLER.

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

`core5_log.py --sd`, puis **ENVOYER PAR USB** sur la Tab5, copie les
journaux de la microSD (et l'image du lecteur QR) dans
`~/core5-logs/sd_<date>/` sans retirer la carte ; un fichier déjà reçu n'est
pas enregistré une seconde fois. Une fois l'ordinateur servi, **EFFACER LES
JOURNAUX ENVOYÉS** sur la Tab5, puis **CONFIRMER**, retire exactement les
fichiers envoyés : le prochain signalement repart propre. Joins les fichiers
à un [signalement sur GitHub](https://github.com/Pierre747/Core5/issues).

## Dépannage

**La pastille dit AUCUN MODULE.** Un compagnon sur le port USB-A : il doit
avoir le firmware **compagnon USB** ([flasheur MeshCore](https://flasher.meshcore.io)),
pas le Bluetooth ni le répéteur ; Options › Radio LoRa › Module radio dit ce
que le port USB a vu. Un Unit C6L : vérifie qu'il est dans le port Grove, en
mode Grove, avec un firmware MeshCore compagnon
([flasheur web](https://pierre747.github.io/meshcore-m5stack-unit-c6l/)) ;
CORE5 essaie les deux câblages tout seul et garde celui qui répond.

**Personne ne reçoit mes messages.** Tous les nœuds doivent avoir les mêmes
réglages LoRa (Options › Radio LoRa). Annonce-toi (appui long pour le flood)
et regarde le bruit dans le relevé radio.

**Pas de carte.** Sans Wi-Fi, seules les tuiles déjà dans le cache ou sur la
carte s'affichent. Le réglage rapide *Hors ligne* bloque toute requête
Internet.

**Toujours en anglais après GET Français.** La langue s'applique après
**RESTART**. Si la page dit que le pack est plus ancien que le firmware, fais
**METTRE À JOUR**.

**INSTALLER refuse la mise à jour (signature).** Le fichier téléchargé n'est
pas signé par la même clé que la version en cours, ou il est abîmé : rien n'a
changé. Une Tab5 flashée avec une version compilée soi-même (non signée)
n'accepte aucune mise à jour par le Wi-Fi : reflashe la version de la Release
par USB.

**La Tab5 est revenue à l'ancienne version.** La nouvelle n'a pas atteint les
écrans : la Tab5 est revenue à la précédente, comme prévu. Le journal série
le dit (`was refused at start-up`) ; joins-le à un signalement.

**Autre chose.** [Signale-le](#signaler-un-problème) : ça prend deux
minutes, et le rapport dit ce qui s'est mal passé.

## Limites connues

- La radio : un compagnon MeshCore en firmware compagnon USB sur le port
  USB-A (voir [Préparer un compagnon USB](#préparer-un-compagnon-usb) ; les
  cartes à puce USB-série sont en essai depuis la 0.9.35), ou le Unit C6L sur
  le port Grove, ou un compagnon Bluetooth (en essai depuis la 0.9.36) ; pas
  encore de puce Prolific PL2303.
- L'effacement d'urgence supprime les fichiers sans les écraser, et garde
  les canaux de la radio.
- La 0.9.20 s'installe par USB (la mémoire de la Tab5 est réorganisée) ;
  les versions suivantes s'installent depuis les Options.
- Le module Wi-Fi ESP32-C6 de la Tab5 n'est jamais mis à jour par CORE5.
- 10 conversations au plus (canaux, messages directs et rooms ensemble) ;
  500 nœuds ; 200 messages par conversation.
- Les claviers et souris Bluetooth ne sont pas encore disponibles (pas de
  pilote sur la Tab5).
- L'interface ne peut pas être agrandie ; le texte est dimensionné pour
  l'écran de 5 pouces.
- Le journal série affiche au démarrage un avertissement de version de la
  puce Wi-Fi ESP32-C6 (`major version mismatch`) : attendu, le Wi-Fi marche
  avec le firmware d'usine du C6, que CORE5 ne met jamais à jour.
- Construit pour les ESP32-P4 de révision 1.x (`esptool` l'affiche) ; une
  puce de révision 3.x demande une recompilation (voir plus bas).

## Pour les développeurs

CORE5 est écrit en C99 avec [LVGL](https://lvgl.io). Les écrans
(`src/ui/`) et l'application (`src/app/`) sont les mêmes dans le simulateur
sur ordinateur et sur la Tab5 ; seul ce qui touche la carte électronique vit
dans `firmware/main/tab5_*.c`. Règles : [AGENTS.md](AGENTS.md) ; limites
matérielles auxquelles confronter chaque proposition :
[CONTRAINTES_TAB5.md](docs/CONTRAINTES_TAB5.md).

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

Une soixantaine de tests : modèle et protocole compagnon, historique,
stockage, cartes, chaque écran en 1280 × 720 et 320 × 480. AddressSanitizer
et UndefinedBehaviorSanitizer tournent dans un dossier de construction à
part :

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

`build/tests/capture_vector_v3 <dossier>` enregistre chaque écran (en
français ; `CORE5_TEST_LANG=en` pour l'anglais) : les images de cette page en
viennent.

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
`core5_tab5.bin`, `flash_args`, l'image complète (`esptool --chip esp32p4
merge-bin -o core5-complet.bin @flash_args`), `lang/*.lang`,
`tools/core5_log.py` et leurs `SHA256SUMS`. La version affichée au démarrage
est le commit Git : compiler après le commit.

**Signature (0.9.20).** La compilation produit un programme **non signé**
(`CONFIG_SECURE_BOOT_BUILD_SIGNED_BINARIES=n`) : la clé privée RSA-3072
reste sur l'ordinateur de la personne qui publie, jamais dans le dépôt ni sur
la machine de compilation. `scripts/signer.fish` signe le programme avec
`espsecure sign-data --version 2`, vérifie la signature et refait l'image
complète. Aucun eFuse n'est touché (pas de secure boot matériel) : la Tab5
accepte une mise à jour signée par la même clé que le programme en cours.
Un programme non signé fonctionne, mais refuse toute mise à jour par le
Wi-Fi. Table des partitions : `firmware/partitions.csv` (deux places de
6 Mo, `ota_0` et `ota_1`, retour automatique à la précédente si la nouvelle
n'atteint pas les écrans).

### Langues et polices

Chaque texte du code est en anglais américain, par `_("…")` (ou `N_("…")`
dans une table). Un pack, `lang/<code>.lang`, a un en-tête (`@code`,
`@name`, `@decimal`, `@date`, `@version`) et des paires `msgid` / `msgstr` ;
les conversions printf doivent rester les mêmes, dans le même ordre.
`python3 tools/i18n/check.py` liste ce qui manque à chaque pack. Quand une
version ajoute des textes, relève `MESHCORE_CORE5_TEXTS_VERSION` dans
`src/app/meshcore_version.h`.

Les polices se choisissent dans `src/ui/meshcore_typography.c` seulement ;
`src/ui/fonts/` est généré par `tools/fonts/generate.py`, jamais modifié à
la main ([sources et licences](assets/fonts/README.md)).

### Cette documentation

`DOCUMENTATION.md` et `DOCUMENTATION.fr.md` en sont la source : garder les
deux langues avec les mêmes sections, dans le même ordre.
`python3 scripts/build_docs_page.py` en fait le site (`site/documentation/`),
avec ses thèmes clair et sombre ; le workflow Pages le fait à chaque envoi
sur `main`.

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
  licences propres. Les TTF **et les ressources C dérivées** d'Oxanium et
  Rajdhani restent sous **SIL Open Font License 1.1** et ne sont pas
  relicenciées sous MIT ([THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).
- [MeshCore](https://github.com/meshcore-dev/MeshCore), le maillage LoRa
  ouvert avec lequel CORE5 dialogue. Données cartographiques © contributeurs
  OpenStreetMap ; tuiles CARTO et Geoapify selon leurs propres conditions.
- Le style du site de documentation vient du
  [flasheur web MeshCore C6L](https://pierre747.github.io/meshcore-m5stack-unit-c6l/),
  icônes [Lucide](https://lucide.dev) (ISC).

<sub>Projet communautaire indépendant, non affilié à MeshCore, M5Stack ni
Espressif.</sub>
