# Journal des versions

**Français** · [English](CHANGELOG.md)

Chaque version de CORE5 pour la M5Stack Tab5, de la plus récente à la plus
ancienne. **Majeur** : ce qu'un utilisateur remarque. **Mineur** : petits
changements, correctifs et ce qui ne se voit que dans le journal série.
Jusqu'à la 0.9.19, les versions étaient des paquets bêta partagés pour les
essais ; la première Release GitHub publique est la 0.9.20.

Format inspiré de [Keep a Changelog](https://keepachangelog.com/fr/). Les notes
techniques détaillées sont dans [docs/FIRMWARE_TAB5.md](docs/FIRMWARE_TAB5.md).

## 1.3.0 — 02/01/2027 (stable)

La troisième version stable. Elle reprend tout ce qu'ont apporté les versions
1.1.1 à 1.2.2 depuis la dernière stable (1.1.0), sans changement de
fonctionnement par rapport à la 1.2.2.

### Majeur
- **Administration des répéteurs à distance** : fiche d'un répéteur ›
  **ADMIN**. Version, voisins (nom, depuis quand, SNR), horloge et mise à
  l'heure, annonce, nom, puissance d'émission, intervalle d'annonce,
  redémarrage, et une **console** pour n'importe quelle commande MeshCore
  (1.2.0).
- **Mots de passe admin retenus par répéteur**, chiffrés pour cette Tab5
  comme les mots de passe Wi-Fi, avec ou sans microSD (1.2.0).
- **Pointage d'antenne** : fiche d'un répéteur › **POINTER**, le SNR dans
  les deux sens toutes les 3 à 5 s, le meilleur, le RSSI, les 40 dernières
  mesures et un bip plus aigu quand la liaison s'améliore (1.2.1).
- **Partager une position** : la touche **📍** du champ de message ajoute ta
  position (GPS, fixe ou pointée, jamais l'approximative par Internet) ;
  **SUR LA CARTE** sous chaque message qui contient des coordonnées, avec le
  nom de l'expéditeur et la distance (1.2.2).
- **Alimentation faible** (issues #8 et #9) : charge rapide coupée tant
  qu'aucune vraie batterie n'est vue, démarrage en douceur après une chute de
  tension (écran limité, Wi-Fi retardé ou coupé), et les chutes comme les
  redémarrages USB d'un port trop faible ne comptent plus comme des démarrages
  ratés : plus de boucle, plus de retour forcé aux anciens réglages (1.1.1 à
  1.1.6).
- **Rétroéclairage réglable jusqu'à 1 %**, curseur plus grand avec **−** et
  **+** (1.1.4, 1.1.5). Sur certains écrans (ST7121), la lumière ne baisse
  plus sous environ 25 % : la documentation le dit (1.1.8).
- **Page Mise à jour** : RECHERCHER et INSTALLER côte à côte, loin des
  interrupteurs (1.1.6).

### Mineur
- Dans les VOISINS, un voisin entendu il y a plus d'un mois s'affiche « il y
  a longtemps (ou horloge changée) » (1.2.1).
- Journal de bord : sous-alimentations de l'écran, journal USB non lu, images
  manquées et erreurs de liaison de l'écran, avec l'heure (1.1.2 à 1.1.8).
- Documentation : un câble USB à LED brouille la radio, prends un câble de
  données simple (issue #9) ; entrées de dépannage « Alimentation trop
  faible », éclair cyan et « La radio ne reçoit presque plus rien ».
- README : les nouvelles fonctions, l'allemand et le chinois ; remerciements à
  ArtGateOne.
- Packs de langue 1.3.0 (français, espagnol, allemand, chinois), complets et
  intégrés au firmware.

## 1.2.2 — 02/01/2027 (bêta)

### Majeur
- **Partager une position** : une touche **📍** à côté du champ de message
  met ta position dans le message (`44.49850 N, 0.16600 E`) : le fix GPS, la
  position fixe ou le point touché sur la carte, jamais la position
  approximative par Internet. Sans microSD.
- **SUR LA CARTE** sous chaque message qui contient des coordonnées (en degrés
  décimaux, de CORE5 ou de n'importe quelle appli MeshCore) :
  une touche montre le point sur la carte, avec le nom de l'expéditeur, un
  trait depuis toi et la distance.

### Mineur
- Carte : ouvrir un chemin ou une position avec le clavier ouvert pouvait
  tomber sur une mauvaise page ; le clavier se ferme d'abord.
- Packs de langue 1.2.2, images de la documentation : partage de position.

## 1.2.1 — 02/01/2027 (bêta)

### Majeur
- **Pointage d'antenne** : fiche d'un répéteur › **POINTER**. Une mesure
  toutes les 3 à 5 s (trace-route) : le SNR avec lequel il t'entend et celui
  avec lequel tu l'entends, en gros et en couleur, le meilleur de chaque
  sens, le RSSI de la réponse, les 40 dernières mesures en barres, et un bip
  par mesure, plus aigu quand la liaison s'améliore (BIP le coupe). Sans
  microSD.

### Mineur
- Administration : dans les VOISINS, un voisin « entendu » il y a plus d'un
  mois s'affiche « il y a longtemps (ou horloge changée) » au lieu d'un faux
  « il y a 46 jours » (l'horloge du répéteur réglée après coup fausse son
  âge).
- Fiche d'un répéteur : boutons courts **ADMIN** et **POINTER**, pour tenir
  sur deux lignes même en 1024 px de large.
- Packs de langue 1.2.1, image de la documentation : pointage d'antenne.

## 1.2.0 — 01/01/2027 (bêta)

### Majeur
- **Administration des répéteurs à distance** : fiche d'un répéteur ›
  **ADMINISTRATION**. Connexion avec son mot de passe admin, puis en un
  appui : version, voisins (avec leur nom, depuis quand et leur SNR),
  horloge et mise à l'heure, annonce, nom, puissance d'émission, intervalle
  d'annonce, redémarrage (deux appuis) et déconnexion. Sans microSD.
- **Console** : n'importe quelle commande du répéteur MeshCore, les 16
  dernières avec leurs réponses, et ↑ pour rappeler les précédentes.
- **Mots de passe admin retenus par répéteur**, chiffrés pour cette Tab5
  comme les mots de passe Wi-Fi (`core5/admin.bin`, microSD ou mémoire de la
  Tab5), 16 répéteurs au plus ; **OUBLIER** l'efface, un mot de passe refusé
  est oublié tout seul.

### Mineur
- Un mot de passe qui ne donne que les droits invité est signalé comme tel
  (la radio dit si la connexion est admin).
- Les réponses de la console ne vont jamais dans les conversations.
- L'effacement d'urgence supprime aussi `core5/admin.bin`.
- Documentation : un câble à LED entre la Tab5 et un compagnon USB brouille
  la radio (issue #9, merci ArtGateOne) ; prends un câble de données simple.
  Nouvelle entrée du dépannage : « La radio ne reçoit presque plus rien ».
- La fenêtre d'administration n'est construite qu'à sa première ouverture
  (mémoire).
- Packs de langue 1.2.0 ; le simulateur a une console de répéteur pour les
  essais.
- Images de la documentation : connexion et console d'administration.

## 1.1.8 — 01/01/2027 (bêta)

### Majeur
- **Test du rétroéclairage retiré** d'Options › Diagnostic : il a donné sa
  réponse. Sur le ST7121 de Pierre, la lumière ne baisse plus sous environ
  25 %, à 200 Hz, 1 kHz, 5 kHz comme à 20 kHz : le circuit des LED de l'écran
  garde un courant minimal. La PWM reste à 5 kHz (comme le BSP de M5Stack)
  et le curseur de 1 à 100 % pour les écrans qui le suivent ; la
  documentation le dit, et renvoie à la vision nocturne pour la nuit.

### Mineur
- Gardé de la 1.1.7 : les sous-alimentations de l'écran (le flash bleu-cyan)
  et le journal USB non lu, dans le journal de bord avec l'heure, jusqu'à ce
  qu'on comprenne le flash cyan après ENVOYER PAR USB.
- Packs de langue revenus aux textes de la 1.1.3 (ceux du test retirés).

## 1.1.7 — 01/01/2027 (bêta, diagnostic)

### Majeur
- **Test du rétroéclairage** dans Options › Diagnostic : un écran clair à
  pleine luminosité, puis 1 % avec la PWM du rétroéclairage à 200 Hz, 1 kHz,
  5 kHz (l'habituelle) et 20 kHz, 6 s chacune, pour trouver la fréquence que
  l'écran suit vraiment (ST7121 de Pierre : 1 % à peine plus sombre que
  100 %). Un appui l'arrête. Sans microSD.

### Mineur
- Les sous-alimentations de l'écran (le flash bleu-cyan) vont dans le journal
  de bord avec l'heure, plus seulement dans le journal USB : Pierre ne voit le
  flash sur l'écran de veille horloge qu'après ENVOYER PAR USB, quand plus
  rien ne lit le journal USB.
- Le journal de bord note quand l'ordinateur arrête de lire le journal USB,
  et quand il le relit.
- Packs de langue 1.1.7 (le test du rétroéclairage).
- Images de la documentation mises à jour.

## 1.1.6 — 01/01/2027 (bêta)

### Majeur
- **Un port d'ordinateur qui lâche la liaison USB à chaque démarrage ne fait
  plus tourner la Tab5 en rond** (issue #9) : dans le journal 1.1.5
  d'ArtGateOne, avec un compagnon sur le port USB-A, la Tab5 redémarrait par
  l'USB environ 9 s après chaque démarrage, sans une seule chute de tension,
  donc la 1.1.5 ne comptait aucune coupure : quatre démarrages « ratés »,
  retour à la 1.1.3, et ainsi de suite. Un redémarrage USB qui interrompt un
  démarrage avant qu'il soit bon (ses 30 premières secondes) compte
  maintenant comme une coupure d'alimentation : le démarrage suivant attend
  la radio avant le Wi-Fi, celui d'après garde le Wi-Fi coupé, et les
  réglages comme le programme restent. Un redémarrage USB quand la Tab5
  tourne bien (l'outil de journal) ne change rien.
- **Page Mise à jour plus pratique** : Options › Mise à jour et à propos
  affiche la version à gauche et **RECHERCHER** et **INSTALLER** côte à côte à
  droite, hauts de 56 px (ils étaient l'un sous l'autre sous le texte, juste
  au-dessus des interrupteurs). **Rechercher les mises à jour
  automatiquement** et **Proposer aussi les versions bêta** sont plus bas,
  après un trait, et plus espacés : le doigt qui vise INSTALLER ne tombe plus
  sur un interrupteur. Sur un écran 320×480, les boutons passent sous le
  texte.

### Mineur
- Images de la documentation mises à jour.

## 1.1.5 — 01/01/2027 (bêta)

### Majeur
- **Un port d'ordinateur trop faible ne fait plus boucler la Tab5**
  (issue #9) : quand le port lâche la liaison USB avant que le détecteur de
  chute de tension ne réagisse, la puce redémarre par l'USB. Un tel
  redémarrage pendant une série de chutes compte maintenant comme une chute de
  plus : le démarrage suivant garde le Wi-Fi coupé, le bandeau le dit, et ces
  redémarrages ne remettent plus les derniers bons réglages ni le programme
  précédent (journal 1.1.3 d'ArtGateOne : retour à la 1.1.2 au bout de
  quatre). Un redémarrage USB après un bon démarrage (l'outil de journal) ne
  change rien.
- **Rétroéclairage plus facile à régler** : un curseur plus long avec un
  bouton de 44 px et une large marge tactile, des boutons **−** et **+** pour
  des pas exacts (1 % sous 10 %, 5 % au-dessus), et plus d'espace autour de
  la ligne. Le curseur du volume a le même bouton.

### Mineur
- L'ESP32-C6 (Wi-Fi) n'est alimenté tôt que si aucune chute de tension n'est
  en cours de comptage (après le garde-fou de démarrage, plus avant).
- Images de la documentation mises à jour.

## 1.1.4 — 01/01/2027 (bêta)

### Majeur
- **Rétroéclairage jusqu'à 1 %** (issue #8) : Options › Écran et
  verrouillage, par pas de 1 % sous 10 % et de 5 % au-dessus (10 % était le
  minimum avant). Les valeurs les plus basses économisent le plus, utile sans
  la batterie ; l'écran de veille reste à 10 %, ou moins si le réglage est
  plus bas.

### Mineur
- README : remerciements à ArtGateOne, le premier testeur de CORE5.

## 1.1.3 — 01/01/2027 (bêta)

Un démarrage économe après une chute de tension (issues #8 et #9).

### Majeur
- **Après une chute de tension, CORE5 démarre en douceur** : pour cette
  session, l'écran est au plus à 30 % (bouger la luminosité lève la limite)
  et le Wi-Fi démarre une fois la radio prête, pas en même temps. Après deux
  chutes de suite, le Wi-Fi reste coupé pour la session : l'interrupteur Wi-Fi
  des Options le démarre. Le bandeau « Alimentation trop faible » dit lequel.
  Un démarrage normal ne change rien.
- **Les chutes de tension ne comptent plus comme des démarrages ratés** :
  avant, deux chutes de suite remettaient les réglages du dernier bon
  démarrage (le thème qu'on venait de choisir était perdu) et quatre
  revenaient au programme précédent.

### Mineur
- Après une chute de tension, l'ESP32-C6 (Wi-Fi) n'est plus alimenté dès le
  tout début.
- Le journal de bord (ÉCRIRE LES JOURNAUX) garde aussi les images manquées de
  l'écran et les erreurs de liaison, avec l'heure : l'éclair cyan ne vient
  peut-être que quand aucun ordinateur ne lit le journal série.
- Packs de langue 1.1.3 (français, espagnol, allemand, chinois) : les
  nouveaux bandeaux.

## 1.1.2 — 01/01/2027 (bêta)

Une version de diagnostic : rien ne change à l'usage.

### Mineur
- Journal série, pour attraper un rare éclair cyan d'une demi-seconde sur
  tout l'écran (Tab5 de Pierre, ST7121, au changement de minute de l'écran de
  veille HORLOGE), qui ne laissait jusqu'ici aucune trace dans le journal :
  - `panel: no frame for N ms (about HH:MM:SS…)` quand l'écran reste plus de
    50 ms sans image (environ 17 ms d'habitude) ;
  - `panel link (MIPI-DSI) errors …` quand la liaison vers l'écran signale
    une erreur (vérifiée chaque seconde) ;
  - `screensaver minute (about HH:MM:SS): drawn in N ms…` à chaque nouvelle
    minute de l'écran de veille ;
  - `panel: N frames/s sent, longest interval N ms, link errors N` une fois
    par minute.
- Documentation : une entrée de dépannage pour un éclair cyan.

## 1.1.1 — 01/01/2027 (bêta)

Correctifs d'alimentation pour une Tab5 sans sa batterie (issue #9).

### Majeur
- **La charge rapide reste coupée tant qu'aucune vraie batterie n'est vue.**
  Sans batterie, le chargeur de la Tab5 en cherche une sans arrêt, et la
  négociation de charge rapide avec un adaptateur USB-A pouvait faire chuter
  l'alimentation : la Tab5 redémarrait sur des chutes de tension, après un
  changement de thème ou une mise à jour. La charge rapide n'est maintenant
  permise qu'après une minute de batterie présente sans interruption, coupée
  dès qu'elle disparaît, et coupée pour toute la session après une chute de
  tension. La batterie se charge quand même, au régime 5 V simple en attendant.

### Mineur
- Le bandeau « Alimentation trop faible » après une chute de tension ne sonne
  plus (le pic de courant du haut-parleur refaisait chuter une alimentation
  faible) ; la note « Démarrage sécurisé » est muette aussi quand les
  démarrages ratés étaient des chutes de tension.
- Journal série : `quick charge allowed (a pack for a minute)`, `quick charge
  off (no pack)`, `quick charge off for this run: it began after a brown-out`.
- Documentation : une entrée de dépannage pour « Alimentation trop faible ».

## 1.1.0 — 01/01/2027 (stable)

La deuxième version stable. Elle reprend tout ce qu'ont apporté les versions
1.0.1 à 1.0.12 depuis la dernière stable (1.0.0), sans changement de
fonctionnement par rapport à la 1.0.12.

### Majeur
- **Thèmes** : VIOLET, AMBRE, GLACIER et JOUR (clair, pour le plein soleil),
  avec une carte claire en thème JOUR (1.0.7 à 1.0.11).
- **Vision nocturne** lisible sur tous les thèmes, et **automatique** en
  option : à heures choisies ou du coucher au lever du soleil (1.0.9 à
  1.0.12).
- **Langues** : allemand et chinois en plus du français, de l'espagnol et de
  l'anglais ; les 3 000 caractères chinois courants à télécharger (1.0.7,
  1.0.9).
- **Écrans de veille** : HORLOGE, RADAR et TABLEAU DE GARDE (1.0.9).
- **Carte** : plus fluide au doigt, plus de blocage du PPA sur les écrans
  ST7121 et ST7123 (1.0.8, 1.0.9).
- **Messages** : Répondre à un message d'un canal ou d'un salon (issue #7,
  1.0.4) ; lecteur de QR code réparé et sûr (1.0.5, 1.0.6).
- **Heure juste dès le démarrage** avec le bon fuseau horaire (issue #8,
  1.0.8).
- **Mémoire de la Tab5** : moins d'écritures et réparée toute seule quand elle
  se remplit de morceaux perdus (issue #6, 1.0.1, 1.0.3).
- **Packs de langue 1.1.0** (français, espagnol, allemand, chinois), complets
  et intégrés au firmware.

### Mineur
- Flèches, chiffres en exposant et en indice dans les noms (issue #5) ; bandeau
  « Alimentation trop faible » après une coupure de tension ; bouton des
  langues grisé « À JOUR » ; Options dans la barre de gauche ramène aux tuiles.

## 1.0.12 — 01/01/2027

### Majeur
- **Vision nocturne automatique**, une option (ARRÊT par défaut) dans
  Options › Écran et verrouillage : HEURES (de 21 h à 7 h au départ, réglables
  par demi-heure) ou SOLEIL (du coucher au lever du soleil, calculés d'après
  la position de la Tab5 et la date). Le bouton rapide la change toujours à la
  main jusqu'au prochain passage. Sans microSD.
- **Boutons choisis lisibles en vision nocturne sur le thème JOUR** : le fond
  bleu d'un bouton choisi (QWERTY, Français…) reste sombre sous son texte vif,
  au lieu de rose sur rouge (photo du 01/01).
- **Options dans la barre de gauche** ramène aux tuiles depuis n'importe quelle
  page des options, comme ‹ OPTIONS.

### Mineur
- Écran de veille RADAR : un nom qui en couvrirait un autre est laissé de
  côté (son point reste).
- Documentation : nouvelles images (écrans de veille RADAR et TABLEAU DE GARDE,
  Clavier et langue, vision nocturne en violet et en jour), en français et en
  anglais.

## 1.0.11 — 01/01/2027

### Majeur
- **Carte en thème JOUR, nette en vision nocturne** : au lieu de passer à
  Positron (dont les routes blanches sur fond clair disparaissaient une fois
  inversées, photo du 01/01), la carte sombre choisie est éclaircie tuile par
  tuile : fond clair, routes et textes sombres. La vision nocturne, qui inverse
  le thème JOUR, redonne exactement la carte sombre en rouge. Sans microSD.
- **Vision nocturne en thème JOUR, icônes et radar** : les encres colorées du
  thème JOUR (cyan, ambre, vert : icônes de Position, Wi-Fi, Date et heure,
  Radio LoRa, et le radar) comptent leur couleur comme de l'encre et sortent
  aussi vives que sur un thème sombre ; les gris ne sont pas touchés.

## 1.0.10 — 01/01/2027

### Majeur
- **Vision nocturne avec le thème JOUR, bien lisible** : la luminosité prise
  en compte est celle que perçoit l'œil, et une courbe à part remonte les tons
  moyens. Les sous-titres gris, les bordures des cartes et les accents (bleus
  en thème JOUR) ne s'éteignent plus ; le rendu rejoint celui d'un thème sombre
  en vision nocturne (photos du 01/01). Sans microSD.
- **Carte en thème JOUR** : une carte sombre choisie (CARTO Dark Matter,
  Geoapify Dark Matter, OpenStreetMap sombre) s'affiche dans sa version claire.
  En vision nocturne, on obtient une carte sombre aux traits rouges au lieu
  d'un grand aplat orange. Ton choix reste enregistré pour les thèmes sombres.

## 1.0.9 — 01/01/2027

### Majeur
- **Caractères chinois complets** : Options › Clavier et langue › OBTENIR LES
  CARACTÈRES CHINOIS télécharge les 3 000 caractères courants qui manquaient
  (environ 0,9 Mo, dans `core5/fonts`), pour les noms et messages reçus en
  chinois ; utilisés après un redémarrage. Wi-Fi nécessaire, pas de microSD
  (sans carte, le fichier va dans la mémoire de la Tab5).
- **Écran de veille, deux styles de plus** : RADAR (un balayage lent au-dessus
  des nœuds entendus) et TABLEAU DE GARDE (l'heure et un court relevé :
  messages, nœuds, le dernier entendu, radio, batterie), à côté de HORLOGE,
  dans Options › Écran et verrouillage. Sans microSD.
- **Cartes claires** : CARTO Positron et Geoapify Positron, les versions
  claires de Dark Matter. Avec le thème JOUR, la carte par défaut s'affiche
  en clair (un fond choisi reste tel quel).
- **Vision nocturne avec le thème JOUR** : le filtre inverse d'abord la
  luminosité, le fond clair devient noir et le texte rouge vif, au lieu d'un
  grand aplat rouge éblouissant (retour d'ArtGateOne, issue #8). Sans microSD.
- **Carte plus fluide** : pendant qu'un doigt déplace ou pince la carte, les
  fondus des bords et la séquence d'acquisition attendent ; ils reviennent dès
  que le doigt se lève.

### Mineur
- Bouton de mise à jour des langues grisé et « À JOUR » quand le pack utilisé
  a déjà les textes de cette version ; actif seulement quand il y a quelque
  chose à télécharger.
- **Alimentation trop faible** : après un redémarrage dû à une baisse de
  tension (sans batterie, sur le port USB d'un ordinateur), un bandeau le dit
  et conseille un chargeur secteur ou la batterie.
- Chiffres en exposant (⁰, ⁴ à ⁹) dans les noms de nœuds, au lieu d'une case
  vide (journal d'ArtGateOne, issue #8) : sous-ensemble de Source Sans 3
  (OFL) dans `assets/fonts/source-sans-3/`.
- Thème JOUR : les noms des nœuds du radar de l'accueil gardent toute leur
  encre (ceux sans position étaient trop pâles).
- Journal de la carte : le nombre de passes dessinées sans les fondus.

## 1.0.8 — 01/01/2027

### Majeur
- **Heure juste dès le démarrage (issue #8)** : le fuseau horaire n'était
  appliqué à l'horloge qu'au premier changement d'un réglage ; jusque-là,
  l'heure affichée était l'heure UTC, une heure trop tôt en France ou en
  Pologne l'hiver. Il l'est maintenant au démarrage et à chaque changement,
  que l'heure soit automatique ou réglée à la main. Sans microSD.
- **Affichage plus sûr sur la page Carte** : les bandes très fines (moins de
  16 pixels) et celles que le PPA gère mal (DIG-734) sont tournées par le
  processeur, plus par le PPA. Ce sont elles qui se perdaient sur les écrans
  ST7121 et ST7123 et bloquaient ensuite le PPA.

### Mineur
- Thème JOUR : les petits libellés gris (accueil, carte) sont plus sombres,
  pour se lire sur fond clair.
- Journal : « display: N thin area(s) turned by the CPU » quand des bandes
  fines ont été gardées hors du PPA.
- Documentation : nouvelles images (Thème dans Options › Écran et
  verrouillage, les quatre thèmes côte à côte), en français et en anglais.

## 1.0.7 — 01/01/2027

### Majeur
- **Thèmes** : Options › Écran et verrouillage › Thème, au choix **VIOLET**
  (les couleurs d'origine), **AMBRE** (ambre sur noir chaud), **GLACIER**
  (bleu glacier et menthe) ou **JOUR** (clair, pour lire en plein soleil).
  Le nouveau thème s'applique après REDÉMARRER. La vision nocturne devient un
  réglage à part (NORMAL / VISION NOCTURNE), par-dessus n'importe quel thème.
  Sans microSD.
- **Allemand** : toute l'interface en allemand, intégrée au firmware (choix
  dans l'assistant d'accueil ou Options › Clavier et langue). Sans microSD.
- **Chinois** : toute l'interface en chinois simplifié, avec ses caractères
  (police Noto Sans CJK SC réduite à ceux de l'interface), intégrée au
  firmware. Sans microSD. Un nom ou message reçu en chinois n'affiche pour
  l'instant que ces caractères-là.

### Mineur
- Les couleurs de tous les écrans passent par un seul endroit
  (`meshcore_theme.c`), vérifié par un test.
- Un pack de langue peut dire `@plural none` : plus de « s » du pluriel
  anglais collé à un mot (chinois).
- Options › Stockage : « 2 points d’accès Wi-Fi » au lieu de « 2 réseaux
  Wi-Fi » en français, et plus de « networkx » en anglais.
- Firmware : environ 0,95 Mo libres sur 6 (15 %).

## 1.0.6 — 31/12/2026

### Majeur
- **Lecteur QR : plus de redémarrage à la lecture d'un code.** Décoder un QR
  code demande environ 9 Ko de pile, et la tâche de la caméra n'en avait que
  8 : le premier code lu la faisait déborder (écran cyan, puis redémarrage).
  Elle en a maintenant 24, prises dans la PSRAM.
- **QR code invalide** : le lecteur n'accepte que les liens MeshCore d'un
  contact ou d'un canal ; pour tout autre code (texte, site web, code
  illisible, contenu binaire ou trop long), il affiche « QR code invalide »
  et continue de viser. Rien n'est ajouté avant ta confirmation. Sans microSD.

### Mineur
- Liens MeshCore plus stricts : un nom avec un caractère de contrôle (saut de
  ligne, échappement) ou un paramètre donné deux fois sont refusés.
- Journal : le contenu d'un QR code n'y est jamais écrit, seulement « contact »,
  « canal » ou « invalide », une fois toutes les 5 secondes au plus.

## 1.0.5 — 31/12/2026

### Majeur
- **Lecteur QR réparé** : il restait noir. La caméra était bien trouvée, mais
  il ne restait plus de place pour l'enregistrer parmi les systèmes de
  fichiers de la Tab5 (8 places, toutes prises avec la microSD, la mémoire
  interne, les liaisons série et le réseau). CORE5 en prévoit maintenant 16.
  Sans microSD.

### Mineur
- Journal : si la caméra ne démarre pas faute de place, le journal le dit et
  liste les systèmes de fichiers enregistrés.
- `core5_log.py` sous Linux et macOS : ouvrir le port ne redémarre plus la
  Tab5 avec `--no-reset` (la ligne DTR baissait avant RTS, ce qui commande un
  redémarrage ; un essai de 4 heures sur batterie a été coupé ainsi).

## 1.0.4 — 31/12/2026

### Majeur
- **Répondre** à un message (issue #7) : un appui long sur un message reçu dans
  un canal ou un salon propose **Répondre**, qui met `@[nom]` de l'expéditeur
  au début du message et ouvre le clavier, comme les applications MeshCore.
  Sans microSD.

## 1.0.3 — 30/12/2026

### Majeur
- Mémoire interne de la Tab5 réparée toute seule (issue #6) : quand plus de
  1 Mo y est pris par des morceaux qu'aucun fichier n'utilise (2,4 Mo chez
  ArtGateOne, laissés par les redémarrages forcés de la 0.9.52), CORE5 garde
  les fichiers en mémoire, les copie d'abord sur la microSD s'il y en a une
  (`core5/backup/internal-repair`), reformate la mémoire interne et remet les
  fichiers. Les tuiles de carte ne sont pas remises (elles reviennent
  d'Internet). Marche aussi sans microSD.
- Flèches dans les noms et les messages (← ↑ → ↓ ↔ ↕ ⇔) : `2192` manquait dans
  le journal 1.0.2 d'ArtGateOne (issue #5). Sans microSD.

## 1.0.2 — 30/12/2026

### Majeur
- Chiffres en exposant et en indice dans les noms et les messages (⁴ ⁵ ⁶ ⁷ ⁸ ⁹ ⁿ, ₀ à ₉) :
  ils manquaient dans un nom du réseau de Cracovie (issue #5). Sans microSD.

### Mineur
- Journal : un saut de ligne, un joint d'émoji ou un sélecteur de variante
  n'est plus signalé comme `text: no glyph for …` (seuls comptent les
  caractères qui devraient se voir). Un nom aux octets abîmés (UTF-8 cassé),
  affiché avec un rectangle, est maintenant signalé comme `FFFD`.
- Journal : le détail de la mémoire interne (`internal storage: …`) s'affiche
  vraiment avec une microSD ; en 1.0.1, il était demandé trop tôt et ne
  disait rien.

## 1.0.1 — 30/12/2026

### Mineur
- Usure de la mémoire de la Tab5 (issue #6) : ce que CORE5 apprend des
  nœuds et la liste des nœuds déjà annoncés sont écrits au plus toutes les
  **10 minutes** (au lieu de 30 s), et avant chaque redémarrage. Une coupure
  de courant en perd au plus 10 minutes, que les annonces suivantes
  rapportent. Sans microSD.
- Journal série : les caractères qu'aucune police ne sait dessiner sont
  listés une fois chacun (`text: no glyph for …`), pour compléter les polices
  d'après les vrais noms reçus (issue #5).
- Journal série : la mémoire de la Tab5 remplie à plus de moitié est
  détaillée au démarrage même avec une microSD, dossier par dossier, avec la
  place qu'aucun fichier n'occupe (issue #6 : 1 Mo libre sur 4).

## 1.0.0 — 29/12/2026 (stable)

La première version complète de CORE5. Elle reprend tout ce qu'ont apporté
les versions 0.9.44 à 0.9.54 depuis la dernière stable (0.9.43), sans
changement de fonctionnement par rapport à la 0.9.54.

### Majeur
- **Ce que la 1.0 apporte depuis la 0.9.43** : infos d'un message, noms
  donnés aux nœuds, réponses rapides (0.9.44) ; chemin d'un message sur la
  carte, même sans GPS (0.9.46 à 0.9.48) ; tout ce que DISCOVER apprend des
  répéteurs (0.9.49, 0.9.50) ; horloge de la Tab5, GPS trouvés seuls et
  CORE5 sans microSD (0.9.51) ; compagnons USB fiables (0.9.52) ; plus de gel
  sans microSD sur un réseau chargé, Unit GPS sur le port Grove, 1 407 émojis
  et 259 drapeaux, lettres de toute l'Europe (0.9.53) ; accents par appui
  long au clavier (0.9.54).
- **Packs de langue 1.0.0** (français, espagnol) : à jour avec tous les
  textes, intégrés au firmware. Un pack plus ancien laissé sur la microSD
  est remplacé tout seul par celui du firmware ; Options › Clavier et langue
  le dit, et **METTRE À JOUR** le récrit sur la carte.

### Mineur
- Documentation relue en français et en anglais pour la 1.0 : sans microSD
  (petite carte hors ligne), GPS sur le port Grove, cartes USB vérifiées,
  alphabets, licences des polices et des émojis, commandes de
  `core5_log.py --sd` pour les trois systèmes.

## 0.9.54 — 29/12/2026

### Majeur
- **Accents au clavier** : un appui long sur une lettre montre ses formes
  accentuées au-dessus du doigt, comme sur un téléphone (à â á ä ã å æ ā ă ą
  pour a, ł ĺ ļ ľ ŀ pour l, ß ś š ş ŝ ș pour s…), en minuscules comme en
  majuscules ; en toucher une remplace la lettre tapée, toucher à côté la
  garde. Aussi ¿ ! ¡ sur ?, … · sur le point, « » “ ” sur l'apostrophe.
- Polices : tout le Latin étendu A en plus (tchèque, slovaque, hongrois,
  roumain, turc, croate, langues baltes…), et Ș ș Ț ț du roumain ; ce que
  Rajdhani et Oxanium n'ont pas est dessiné avec Liberation Sans.

Les deux marchent sans microSD.

## 0.9.53 — 29/12/2026

### Majeur
- Lettres polonaises : ą ć ę ł ń ś ź ż et leurs capitales s'affichent dans les
  messages, les noms et les menus, en texte normal comme en grand texte
  (issue #5). Seuls le grand chiffre de l'accueil et le logo, en D-DIN, n'en
  ont pas (la police ne les contient pas). Mémoire interne, sans microSD.
- Émojis (issue #5) : environ 1 400 émojis en couleur au lieu de 172, et les
  259 drapeaux des pays (deux indicateurs régionaux, 🇵🇱), dans les messages,
  les noms et les canaux ; le clavier passe de 172 à 363 émojis (animaux,
  plantes, nourriture, météo, lieux, symboles). Images compressées (palette
  de 64 couleurs) et décompressées dans la PSRAM à leur premier affichage :
  le firmware est **plus petit** qu'avant (24 % de place libre au lieu de
  20 %). Le signe de touche (1️⃣ → 1), les étiquettes et les tons de peau ne
  prennent plus de place. Sans microSD.
- Lettres : tout le Latin-1 en plus du polonais (² ³ ½ ß å ø õ © £…) ; celles
  que Rajdhani n'a pas (² ³ ¹ ½ µ…) sont dessinées avec Oxanium. Sans microSD.
- Tab5 sans carte microSD qui gelait puis redémarrait sur un réseau chargé
  (issue #6) : ce que CORE5 apprend des nœuds (`nodes.txt`) et la liste des
  nœuds déjà annoncés sont écrits au plus toutes les 30 s dans la mémoire de
  la Tab5, et non plus à chaque nœud reçu. Avec des centaines de contacts
  (Cracovie), l'écran ne recevait plus la main, la garde du démarrage
  relançait la Tab5 et, au deuxième essai, remettait les réglages par défaut
  (écran de bienvenue à chaque démarrage, réglages perdus). Le journal série
  signale désormais un passage de la liaison radio de plus de 0,5 s.
- Cache de carte dans la mémoire de la Tab5 (sans microSD) : la 0.9.51 et la
  0.9.52 n'y gardaient en fait aucune tuile (la réserve de 32 Mo prévue pour
  une carte dépassait les 4 Mo de cette mémoire). Il garde maintenant 1 Mo
  libre pour les réglages, compte la place réelle des fichiers (4 Ko au
  moins chacun, 4 Ko par dossier) et retire les dossiers vidés. Au
  démarrage, une mémoire remplie à plus de moitié est détaillée dans le
  journal série.
- Unit GPS sur le port Grove (issue #4) : CORE5 écoute le fil blanc (G54),
  celui sur lequel un Unit GPS M5Stack envoie, et la liaison radio laisse les
  deux fils du port au GPS quand elle passe par l'USB ou le Bluetooth. En
  AUTOMATIQUE, un GPS trouvé sur le port Grove garde le port. Les deux
  marchent sans microSD.

### Mineur
- Documentation : pour un compagnon USB, un câble de données simple, sans LED
  ni charge seule (issue #2 : un câble à LED cassait la liaison).

## 0.9.52 — 27/12/2026

### Mineur
- **Compagnons USB (issue #2, suite)** : un transfert USB raté (câble ou
  alimentation du port USB-A) n'est plus qu'une ligne du journal ; la carte
  n'est rouverte que si le compagnon cesse vraiment de répondre. La 0.9.51 la
  rouvrait à chaque erreur, ce qui coupait la liaison toutes les secondes sur
  un câble bruyant.
- GPS : plus d'avertissement « GPIO 6 is not usable » à chaque tour de
  recherche.

## 0.9.51 — 27/12/2026

### Majeur
- **L'heure juste dès l'allumage.** CORE5 se sert de l'horloge de la Tab5
  (RX8130CE), qui tourne Tab5 éteinte : lue au démarrage, remise à l'heure à
  chaque heure sûre (GPS, réseau), gardée en UTC. Une heure réglée à la main
  y est gardée mais jamais donnée à la radio comme sûre. Sans microSD.
- **Sans microSD, presque tout.** Une petite carte hors ligne (environ 1,5 Mo
  des tuiles regardées) dans la mémoire de la Tab5 ; les journaux aussi (les
  3 derniers gardés) ; et **ENVOYER PAR USB** pour les sauvegardes, copie
  exacte sur l'ordinateur avec `core5_log.py --sd`. Nouvelle section de la
  documentation : « Sans carte microSD ».
- **D'autres GPS reconnus tout seuls.** CORE5 cherche le GPS sur le M5-Bus
  puis sur le port Grove, à 115 200, 38 400 et 9 600 bauds, et garde le
  premier qui parle : Module GNSS M135, Module GPS M003 et COMX GPS, Unit
  GPS v1.1, Unit GPS SMA et Unit GPS s'ajoutent au module GPS v2. Si le GPS
  se tait plus de 10 s, la recherche reprend. Sans carte microSD.

### Mineur
- **Compagnons USB (issue #2, Xiao S3 Wio)** : la liste de contacts envoyée
  d'un bloc par un compagnon USB ne se perd plus (tampon de 8 Ko porté à
  256 Ko) ; un compagnon qui a répondu n'est plus jamais dit « matériel non
  compatible » ; après une erreur USB, la carte est refermée puis rouverte au
  lieu de rester muette.
- `core5_log.py` ne redémarre plus la Tab5 en ouvrant le port USB : avec
  `--no-reset`, le journal commence vraiment là où on en est.
- Lien M5Burner de CORE5 changé : https://burner.m5stack.com/JJ82DR (README
  et documentation).
- Fiche d'un répéteur : une horloge pas encore réglée est dite comme telle,
  avec la date qu'il croit (au lieu de « retarde de 947 j »).
- Journal série : `GPS found on … at … bauds`, `GPS silent … looking for it
  again`, `no GPS heard on the M5-Bus nor the Grove port`.

## 0.9.50 — 18/12/2026

Candidate à la version stable : la 0.9.49 et deux petites corrections vues
sur la Tab5.

### Mineur
- Interrogation après DISCOVER : une session invité déjà ouverte (un état
  que tu venais de demander) compte comme acceptée ; le journal disait
  « guest not tried » alors que l'état, le firmware et les voisins étaient
  arrivés.
- Journal série : la réponse d'horloge de chaque nœud interrogé
  (`clock +7 s from ours`).

## 0.9.49 — 18/12/2026

### Majeur
- **DISCOVER apprend tout ce qu'un répéteur donne** (demandé sur la Tab5,
  18/12). Après chaque DISCOVER, chaque nœud qui a répondu est interrogé, un
  par un : la fiche de ta radio (nom, position annoncée, route) et son cache
  d'annonces (dernière annonce, sauts), puis sur les ondes, à portée
  directe : son propriétaire et son horloge (anonyme), une connexion invité,
  son état (batterie, temps de service, bruit, paquets, temps d'antenne,
  dernier SNR), son firmware et ses voisins avec leur SNR. Affiché dans sa
  fiche ; la ligne de Contacts dit « interrogation : 2/3 ».
- **Positions reprises à chaque annonce** : l'annonce d'un nœud connu ne
  mettait à jour que son nom ; sa fiche est maintenant relue en entier,
  position, type et route compris. C'est ce qui laissait des répéteurs
  sans place dans un chemin.
- **Gardé dans la mémoire de la Tab5** (`core5/config/nodes.txt`, avec ou
  sans microSD) : un répéteur déjà vu garde son nom et sa place sur la carte
  et dans les chemins après un redémarrage, avant sa prochaine annonce. 64
  au plus, les plus anciens sortent d'abord ; les positions des personnes
  ne sont pas gardées ; l'effacement d'urgence efface tout.

### Mineur
- DISCOVER demande les clés publiques entières (préfixes de 8 octets avant).
- Une demande anonyme à un nœud que la radio ne garde pas en fait un contact
  de la radio jusqu'à son redémarrage (comportement de MeshCore, non
  enregistré) : sa prochaine annonce apporte alors sa position.
- Journal série : une ligne par étape (`inquiry 86FE2E: owner answers…`,
  `guest login refused`, `hears 7 node(s)`), un résumé par nœud,
  `node … placed at …` quand une annonce déplace un nœud.
- Tests : toute l'interrogation face à une fausse radio qui suit MyMesh.cpp
  (connexion refusée, nœuds muets), le fichier relu champ par champ, les
  chemins placés depuis les positions gardées, le texte de la fiche.

## 0.9.48 — 18/12/2026

### Majeur
- **Chemin sur la carte depuis ta position Internet** : sans GPS, ni
  position fixe ou pointée, ni position annoncée par ta radio, le trajet
  part maintenant de la position approximative de ton adresse Internet, en
  pointillés, si elle est à moins de 150 km du premier point du trajet. Plus
  loin (une adresse Starlink à Paris), aucun trait, et la carte dit à combien
  de kilomètres elle tombe (essayé sur la Tab5, 18/12 : aucun trait du
  tout). Sans microSD.

### Mineur
- Journal série : `position pointed on the map` et `pointed position
  removed` sont écrits quel que soit le réglage de la trace.
- Tests : le trait en pointillés est vérifié pixel par pixel (tirets et
  trous), et la note « trop loin » avec un point à 500 km.

## 0.9.47 — 18/12/2026

### Majeur
- **Retirer une position pointée** : touche son marqueur sur la carte (sans
  GPS, un appui ailleurs la déplace toujours). Sa fiche POSITION POINTÉE •
  WGS84 donne ses coordonnées, COPIER et **RETIRER** : ta position revient
  au GPS, à la position fixe ou à la position approximative tirée de ton
  adresse Internet (demandé sur la Tab5, 18/12). Marche sans microSD.
- **Écran de veille : plus de flash blanc à chaque minute** (vu sur la
  Tab5, 18/12). LVGL redessinait l'application cachée dessous (la carte et
  ses tuiles comprises) à chaque changement de l'heure ; tant que l'écran de
  veille, l'écran noir ou le verrouillage couvre tout, l'application n'est
  plus dessinée et revient d'un coup au réveil.

### Mineur
- Journal série : `pointed position removed` (en 0.9.47 seulement avec la trace, que la Tab5 n'a pas : écrit quel que soit le réglage dès la version suivante).
- Test : sous l'écran de veille et le verrouillage, l'application n'est pas
  dessinée ; elle l'est de nouveau une fois découverte
  (`test_meshcore_device_ui`, sur un écran qui dessine vraiment).
- Test : la fiche s'ouvre au doigt et son bouton est vérifié à portée
  (`test_meshcore_map`).

## 0.9.46 — 18/12/2026

### Majeur
- **Chemin sur la carte** :
  - pour un message reçu, le menu donne maintenant le même trajet que
    ses Infos : des répéteurs jusqu'à l'expéditeur, l'expéditeur au bout
    s'il annonce sa position. Avant, les répéteurs étaient dans l'ordre du
    paquet et sans l'expéditeur ;
  - sans GPS ni position fixe, le trajet part de la dernière position
    annoncée par ta radio. La position approximative d'Internet n'est
    jamais utilisée : une connexion Starlink la place à Paris. Si aucune
    n'est connue, la carte le dit (« Ta position est inconnue… ») au lieu
    d'un répéteur seul, sans trait (essai sur la Tab5, 18/12).

## 0.9.45 — 18/12/2026

### Majeur
- **Menu des messages réparé** : en 0.9.44, après avoir ouvert la liste
  des réponses rapides, le menu d'un message (Infos, Supprimer, Renvoyer,
  Chemin sur la carte) s'affichait mais ne réagissait plus au doigt. Le
  fond qui ferme la liste restait devant lui (essai sur la Tab5, 18/12).

### Mineur
- **Batterie** : au démarrage avec le câble, le chargeur met quelques
  secondes à démarrer ; CORE5 prenait ces secondes (8,15 V sans courant)
  pour une batterie pleine et affichait 100 % au lieu de 87 %. « Pleine »
  ne compte maintenant qu'après 2 minutes dans cet état.
- Tests : chaque bouton ajouté en 0.9.44 (menu des messages, Infos,
  RENOMMER, réponses rapides et leur section d'Options) est vérifié comme
  le toucherait un doigt, pas seulement par un clic simulé.

## 0.9.44 — 18/12/2026

### Majeur
- **Infos d'un message** : un appui long sur n'importe quel message (DM,
  room, canal) propose **Infos**. On y voit qui l'a envoyé, quand il a été
  envoyé et reçu, son état, la route (directe ou en flood, et combien de
  répéteurs), le signal (SNR et RSSI), combien de fois la radio l'a
  entendu, et **les répéteurs par lesquels il est passé**, nommés quand ils
  sont connus. **CHEMIN SUR LA CARTE** le trace sur la carte et
  **TRACE-ROUTE** lance un trace-route vers l'expéditeur. Ces détails
  radio restent en mémoire vive : ils ne sont pas gardés après un
  redémarrage.
- **Renommer un contact ou un répéteur** : RENOMMER dans sa fiche. Le nom
  choisi passe avant celui de l'administrateur partout (Contacts,
  Messages, carte, Accueil, bandeaux, trace-route, chemins), même quand
  celui-ci change le sien ; le nom annoncé reste visible en petit et la
  recherche trouve les deux. **NOM ANNONCÉ** revient au nom d'origine.
  Rien n'est envoyé sur les ondes : MeshCore réécrit le nom d'un contact
  à chacune de ses annonces, donc CORE5 le garde lui-même, rattaché à la
  clé publique (`core5/config/names.txt`, sur la microSD ou dans la
  mémoire de la Tab5), et dans les sauvegardes.
- **Les nœuds prennent leur nom** : un nœud connu qui s'affichait
  « Répéteur 86FE2E » après un DISCOVER prend son nom à sa prochaine
  annonce (CORE5 relit la fiche que la radio tient à jour). Un nœud
  renommé par son administrateur est renommé dans CORE5 aussi, titres de
  conversation compris.
- **Réponses rapides** : jusqu'à 10 phrases, proposées par le bouton ⚡ à
  côté du champ de message. Un appui met la phrase dans le champ, à
  compléter ou à envoyer telle quelle. Réglées dans Options › Clavier et
  langue › Réponses rapides (modifier, monter, supprimer, AJOUTER,
  EXEMPLES). Gardées avec ou sans microSD, et dans les sauvegardes.
- **Vision nocturne corrigée** : chaque couleur devient un rouge de sa
  luminosité. Le cyan des tuiles d'Options, les icônes et les barres ne
  virent plus au gris.

### Mineur
- Journal série : « MeshCore: node XXXXXX now named "…" (radio's
  contacts) » quand un nœud prend ou change de nom ; « night vision: N
  ms/s » dans la ligne de performances.
- La fiche d'un nœud défile quand elle est plus haute que l'écran
  (trace-route, nom annoncé, boutons sur deux lignes).
- La note du code PIN ne dit plus qu'il est perdu sans carte (il est
  gardé dans la mémoire de la Tab5 depuis la 0.9.11).
- L'effacement d'urgence oublie aussi les noms donnés et les réponses
  rapides.
- Test de la courbe de batterie : il comparait aussi les octets de
  remplissage d'une structure, qui varient d'une compilation à l'autre
  (échec sur certaines machines). Ces octets sont maintenant mis à zéro
  et le test compare champ par champ.
- `MESHCORE_CORE5_VERSION_PATCH` était resté à 41 ; un test vérifie
  désormais qu'il suit la version.

## 0.9.43 — 18/12/2026 (stable)

La première version **stable** : 3 heures d'endurance sur la Tab5 sans
plantage ni fuite de mémoire (18/12) ; elle devient la version conseillée,
aussi sur M5Burner.

### Majeur
- **CORE5 est ouvert à tous les compagnons MeshCore**, plus seulement au
  Unit C6L : un compagnon RAK, Heltec, LilyGO, Seeed… en firmware **USB** sur
  le port USB-A, ou en firmware **Bluetooth** (recherché et associé avec son
  PIN sur la Tab5), ou le Unit C6L sur le port Grove. (Construit de la 0.9.35
  à la 0.9.41 : puces USB-série, Bluetooth, fenêtre RADIO, assistant
  d'accueil.)
- **Candidate 1.0** : rien de nouveau à l'écran ; les derniers détails
  avant la 1.0.
- Le passage à la 1.0 vérifié : une **v1.0.0** stable est proposée à une
  0.9.43, avec ou sans les bêtas, et une 1.0.0 est à jour avec elle.
  L'étiquette doit avoir trois nombres (« v1.0.0 » ; « v1.0 » n'est pas
  une version et ne serait jamais proposée).

### Mineur
- Journal série : la ligne de démarrage ne dit plus « bêta » et nomme les
  trois façons de joindre la radio : « CORE5 0.9.43 (MeshCore par un
  compagnon USB, Bluetooth ou le Unit C6L, Wi-Fi par l'ESP32-C6) ».
- core5_log.py : une partie **endurance** dans le résumé (durée du dernier
  démarrage ; RAM interne libre au début, à la fin et au plus bas ; PSRAM ;
  la tendance, « steady » ou « down by about … KB ») ; un avertissement
  quand plusieurs appareils Espressif sont branchés au PC (un C6L et le
  Tab5 ont les mêmes identifiants).
- **Documentation et README refaits** (FR/EN) : chaque écran recapturé
  depuis le code même de CORE5, en WebP, avec des WebP animés (démarrage,
  assistant d'accueil, association Bluetooth, bandeau, DISCOVER,
  trace-route, route sur la carte) ; le matériel essayé (Unit C6L, GPS
  M5Stack V2 et ses interrupteurs 2 et 7, antenne GNSS BT-104D) ; les trois
  façons de joindre la radio. Images faites par `tests/capture_docs.c` et
  `scripts/docs_images.py`.

## 0.9.42 — 18/12/2026

### Majeur
- **Animations légères**, activées par défaut (Options › Écran et
  verrouillage › Animations), sans jamais redessiner l'écran entier :
  - démarrage : l'écran s'allume en fondu, l'anneau autour du losange CORE5
    se remplit au fil des étapes, et l'Accueil apparaît après un court
    fondu au noir qui cache son premier dessin ;
  - fermeture (mise à jour, langue, REDÉMARRER) : un écran « CORE5
    redémarre… » puis un fondu au noir ;
  - les bandeaux glissent depuis le haut (180 ms, seule leur bande est
    redessinée).
- Les fondus sont faits par le rétroéclairage (LEDC) : aucun dessin, aucun
  calcul.

### Mineur
- Journal série : « radio link: waiting for the radio (bluetooth mode) » au
  démarrage au lieu de « no port (was the Grove port) », plus de « was the
  no port » ; un appareil USB en mode Bluetooth ou Grove est « not used for
  the radio » au lieu de « MeshCore companion expected » ; « closing: fade
  to black » avant un redémarrage.
- Le radar de l'accueil reste fixe : mesuré à 636 × 407 px (258 kpx par
  image), un balayage à 6 images/s occuperait le dessin environ 45 % du
  temps.
- prefs.txt : `animations`.
- 1231 textes (FR, ES).

## 0.9.41 — 18/12/2026

### Majeur
- **Nouvel assistant d'accueil** : jusqu'à six écrans et un récapitulatif.
  Langue et horloge (24 h / 12 h), la radio MeshCore, le **Wi-Fi** (réseaux
  trouvés, mot de passe), le **fuseau horaire** (seulement sans Wi-Fi), ton
  nœud (nom et réglages radio ensemble), le PIN. Chaque écran a **PASSER**,
  plus **TOUT PASSER**. **Prêt** récapitule, une ligne par écran à toucher
  pour y revenir ; CORE5 ne redémarre que si la langue a changé.
- **Chemin sur la carte** : un appui long sur un message de canal relayé
  par un répéteur propose « Chemin sur la carte » : le trajet en ambre de ta
  position à chaque répéteur placé (numérotés, nommés), la vue cadrée, une
  croix pour l'effacer. Un contact joint par des répéteurs a **SUR LA
  CARTE** sur sa fiche (jusqu'au contact s'il annonce sa position).
- **Signal du compagnon Bluetooth** dans le panneau RADIO (« signal
  -61 dBm »), avec un conseil sous -90 dBm.
- L'**icône Bluetooth** de la barre d'état ouvre directement la fenêtre
  RADIO.

### Mineur
- Journal série : les lignes de la radio sous une seule étiquette
  (`radio:`), lues par core5_log.py avec `c6l:`, `usb-radio:` et
  `ble-radio:` ; plus de lignes d'écriture `CMD_DEVICE_QUERY` ratée côté
  compagnon ; une radio sans batterie dite une fois (« no battery (0 mV) »),
  la tension redite seulement après 50 mV d'écart.
- Menu de gauche : seul l'onglet actif reste éclairé ; un onglet touché
  avant ne garde plus de halo violet (un survol laissé par l'écran tactile).
- Quand deux répéteurs partagent un identifiant d'un octet, le chemin
  préfère un répéteur, puis un nœud placé, puis le plus récemment entendu.
- 1228 textes (FR, ES).

## 0.9.40 — 18/12/2026

### Majeur
- **Icône Bluetooth dans la barre d'état**, à droite de l'heure : lavande
  quand le compagnon répond, ambre pendant la connexion, la reconnexion ou
  après une perte. Un appui ouvre Options › Radio LoRa.
- **Bandeaux « Compagnon Bluetooth perdu »** (4 s sans réponse après avoir
  été prêt) **et « revenu »**. Changer de mode n'en affiche aucun.
- **La radio en un geste** : une pastille « RADIO · BLUETOOTH » en haut à
  droite de la carte RÉSEAU de l'accueil (lavande quand la radio répond,
  ambre sinon). Un appui ouvre une fenêtre avec les quatre modes
  (AUTOMATIQUE, COMPAGNON USB, COMPAGNON BLUETOOTH, UNIT C6L (GROVE)), l'état
  de la radio et, en Bluetooth, la recherche et le PIN.
- **Batterie de la radio** dans Options › Radio LoRa : « Batterie de la
  radio : 3,92 V (environ 63 %) ». Demandée au compagnon 2 s après la
  connexion puis chaque minute (CMD_GET_BATT_AND_STORAGE) ; un firmware
  ancien qui refuse n'est redemandé qu'une heure après.
- **Plusieurs compagnons Bluetooth** : jusqu'à quatre restent associés. Le
  panneau liste ceux associés avant (« Autres compagnons déjà associés ») ;
  un appui passe de l'un à l'autre sans réappairer. OUBLIER retire celui
  utilisé (ses clés) et remet le plus récent des autres.

### Mineur
- Wi-Fi : le premier réessai d'un réseau connu part après 0,3 s au lieu de
  1,5 s (refus 2 ou 202 juste après le démarrage de l'ESP32-C6).
- Journal Bluetooth : « securing the link (keys of the last pairing, or the
  PIN) » au lieu de « pairing … (PIN) » quand seules les clés servent ;
  « another companion chosen » au changement de compagnon ;
  « MeshCore: radio battery … mV ».
- prefs.txt : lignes `ble_other1` à `ble_other3`.
- 1181 textes (FR, ES).

## 0.9.39 — 17/12/2026

### Majeur
- **Reconnexion Bluetooth automatique au démarrage.** Le compagnon associé
  n'était recontacté qu'après une recherche : l'état Bluetooth restait
  « indisponible » une fois la pile prête, et la reconnexion n'était tentée
  qu'à l'état « au repos ». Il passe maintenant au repos dès que le
  Bluetooth est prêt : la Tab5 se reconnecte seule, avec les clés de
  l'appairage, sans PIN. Journal : `reconnecting to the paired companion`.

## 0.9.38 — 17/12/2026

### Majeur
- **Le compagnon Bluetooth s'appaire vraiment (PIN).** Essai du 17/12 avec
  le Unit C6L : la 0.9.37 le trouvait et s'y connectait, mais le C6L
  refusait chaque envoi (« write refused (261) », authentification
  insuffisante). Il accepte l'abonnement aux notifications sans
  chiffrement, et CORE5 ne lançait l'appairage que si cet abonnement était
  refusé. Désormais, l'appairage (le PIN, ou les clés de la dernière fois)
  se fait toujours avant que le compagnon soit déclaré prêt et gardé ; un
  envoi refusé faute d'appairage le lance et repart une fois le lien
  chiffré.
- **PIN Bluetooth : six pastilles** au lieu de quatre sur le pavé, et OK
  demande les six chiffres (« 6 chiffres »). Le code de verrouillage de la
  Tab5 garde ses 4 à 6 chiffres.
- **ANNULER l'appairage.** Un bouton ANNULER sous le pavé du PIN et pendant
  la connexion ou l'appairage : le pavé se ferme et l'opération Bluetooth
  s'arrête (« Appairage annulé »). Quitter la page, changer de page ou de
  mode annule tout seul.

## 0.9.37 — 17/12/2026

### Majeur
- **Le Bluetooth prêt en une seconde au lieu d'environ 100.** Le
  firmware ESP-Hosted 1.4.1 de l'ESP32-C6 de la Tab5 allume son Bluetooth
  tout seul et ne connaît pas la demande « BT init » : la 0.9.36 la posait
  quand même, attendait 5 s par essai et réessayait 20 fois. Elle n'est plus
  posée qu'à un firmware C6 2.x ou plus récent, une seule fois. Dans les
  essais de la 0.9.36, le Bluetooth n'avait donc jamais fini de démarrer :
  aucune recherche n'avait pu partir.
- **La recherche démarre dès qu'on choisit BLUETOOTH**, dans les Options
  comme dans l'assistant, si aucun compagnon n'est associé. **RECHERCHER**
  reste touchable pendant le démarrage : « Le Bluetooth de la Tab5
  démarre… la recherche commence dès qu'il est prêt ».
- **Autres appareils à proximité** : les appareils nommés qui ne
  s'annoncent pas comme compagnon MeshCore sont listés et touchables ; la
  connexion vérifie le service.
- Rien trouvé : la phrase dit de vérifier le firmware Bluetooth et qu'aucun
  téléphone n'est connecté au compagnon (il se cache alors).

### Mineur
- Plus d'alerte « port USB-A » en mode BLUETOOTH ou GROVE : un Unit C6L
  alimenté par l'USB-A n'est pas un problème.
- Journal : chaque appareil vu pendant une recherche (nom, adresse, signal,
  service annoncé ou non), le bilan (compagnons, autres appareils, appareils
  sans nom), le temps de démarrage du Bluetooth, et un avertissement si
  l'ESP32-C6 ne répond pas en Bluetooth après 10 s (dit aussi dans le
  panneau).
- 1168 textes (FR, ES).

## 0.9.36 — 17/12/2026

### Majeur
- **Compagnons Bluetooth (en essai).** Tous les compagnons MeshCore en
  firmware Bluetooth offrent le même service (Nordic UART) et le même
  protocole : une seule association dans CORE5 marche pour tous.
  - Options › Radio LoRa › Module radio : nouveau choix **BLUETOOTH**, avec
    **RECHERCHER** (8 s), les compagnons trouvés et leur signal, le **PIN**
    sur un clavier (123456 par défaut, ou celui affiché sur le compagnon),
    puis **OUBLIER**. La Tab5 se reconnecte seule au compagnon associé, sans
    redemander le PIN.
  - **AUTOMATIQUE** : l'USB d'abord, puis le compagnon Bluetooth associé,
    puis le port Grove.
  - **Assistant de bienvenue** : l'étape « Your MeshCore radio » propose
    AUTOMATIC, USB COMPANION, **BLUETOOTH COMPANION** et UNIT C6L (GROVE),
    avec la recherche et le PIN sur place ; la page défile quand elle est
    plus haute que l'écran.
  - Technique : le Bluetooth est celui de l'ESP32-C6 de la Tab5 (HCI par
    ESP-Hosted), la pile NimBLE tourne sur l'ESP32-P4 (central, une liaison,
    mémoire en PSRAM, clés d'appairage dans la NVS). Elle ne démarre que si
    on s'en sert. Le firmware de l'ESP32-C6 n'est pas touché.

### Mineur
- L'alerte « Deux radios » nomme le Bluetooth quand c'est lui qui est
  utilisé ; la radio du port Grove est surveillée aussi pendant le Bluetooth.
- Les réglages gardent le compagnon associé (adresse, type, nom), jamais ses
  clés.
- Documentation (FR/EN) : « Associer un compagnon Bluetooth ».
- Textes : 1161 (français, espagnol).

## 0.9.35 — 17/12/2026

### Majeur
- **CORE5 sans Unit C6L.** Pensé d'abord pour ceux qui ont un compagnon
  MeshCore (RAK, Heltec, LilyGO, Seeed…) et pas de Unit C6L :
  - **cartes à puce USB-série** sur le port USB-A : **CP210x** (Heltec V2/V3,
    anciens T-Beam…), **CH340/CH341**, **CH9102/CH343** et **FTDI**. CORE5
    règle la puce à 115 200 bauds, 8N1, et laisse DTR et RTS au repos pour
    que l'ESP32 derrière ne redémarre pas. En essai : pas encore vérifié sur
    une vraie carte ;
  - **assistant de mise en route** : nouvelle étape **Ta radio MeshCore**
    (AUTOMATIQUE, COMPAGNON USB, UNIT C6L (GROVE)), avec ce qui répond, en
    direct ; cinq étapes au lieu de quatre ;
  - **sans radio**, Options › Radio LoRa dit quoi brancher, l'USB d'abord :
    « Pas encore de radio MeshCore : branche un compagnon MeshCore avec son
    firmware USB sur le port USB-A (ou un Unit C6L sur le port Grove). » ;
  - le message « une carte qui ne répond pas en compagnon » donne le
    flasheur MeshCore (flasher.meshcore.io) ; « En attendant, le port Grove
    est utilisé » n'est plus dit quand aucune radio n'y répond.

### Mineur
- Seule la puce Prolific PL2303 reste « non prise en charge ».
- README, documentation (FR/EN) : le compagnon USB passe en premier, le
  Unit C6L devient l'autre choix.
- `core5_log.py` : le résumé décrit le **dernier** démarrage du fichier (il
  prenait le premier) et le compte ; le fichier porte la version du dernier
  démarrage ; une section **Radio** regroupe le port Grove et l'USB.
- Journal : « radio link » au lieu de « C6L link », messages du port Grove
  sans « Unit C6L ».
- Textes : 1131 (français, espagnol).

## 0.9.34 — 14/12/2026

### Majeur
- **Texte grand : fin du blocage au démarrage.** Le journal du 14/12 (0.9.32)
  a montré la cause : pendant qu'un fil de dessin dessinait un texte, ce
  texte a raccourci ; LVGL s'arrêtait alors sur la nouvelle fin du texte sans
  jamais avancer (15 millions de recherches du caractère U+0000 en 20 s), et
  le démarrage sécurisé redémarrait la Tab5. Chaque texte est désormais
  dessiné depuis sa propre copie, prise au début de son dessin, que rien
  d'autre n'écrit : la boucle ne peut plus se bloquer, quel que soit le texte.
  Le texte grand reste disponible.

### Mineur
- Le journal série signale tout texte changé pendant son dessin
  (`text changed while it was being drawn`, avec l'avant et l'après), pour
  trouver et corriger à la source le texte qui change ; le démarrage
  sécurisé l'ajoute aussi à son message s'il redémarre.
- Test de non-régression : le blocage est reproduit (texte raccourci pendant
  son dessin, LVGL seul reste bloqué) et la copie le supprime.
- Aucune modification de LVGL : la copie passe par l'éditeur de liens
  (`--wrap`).

## 0.9.33 — 14/12/2026

### Majeur
- **INSTALLER et la batterie.** Sur batterie, une mise à jour ne s'installe
  qu'à partir de 20 % : en dessous, INSTALLER est grisé et dit pourquoi
  (« Batterie à 12 % : branche le câble USB-C pour installer »). Avec le câble
  USB-C, toujours. Niveau pas encore connu : seulement avec le câble. Pendant
  le téléchargement, câble retiré et batterie sous 10 % : le téléchargement
  s'arrête proprement, rien ne change. La nouvelle version reste annoncée
  (pastille, bandeau). Une coupure pendant une installation n'a jamais cassé
  la Tab5 (la version en marche reste jusqu'à ce que la nouvelle soit
  vérifiée) : ça évite une installation ratée.

### Mineur
- Contient le diagnostic de la 0.9.32 (démarrage bloqué en texte grand).
- Tests : les étapes de batterie laissent le réseau simulé suivre son cours.
- Packs de langue : 1122 textes.

## 0.9.32 — 14/12/2026

### Mineur
- Démarrage sécurisé vérifié sur la Tab5 (14/12) : avec le texte grand, le
  démarrage a bloqué deux fois, la Tab5 a redémarré seule à chaque fois, et
  le troisième démarrage a remis les réglages du dernier démarrage réussi.
- Diagnostic de ce blocage : un fil de dessin cherche sans fin des
  caractères absents de la petite police du texte grand. Quand un démarrage
  bloque, le journal liste désormais les derniers (`characters sent on to
  the emoji`), pour trouver le texte fautif.

## 0.9.31 — 14/12/2026

### Majeur
- **Matériel non compatible avec CORE5 : la Tab5 le dit.** Un appareil du
  port USB-A qui ne peut pas marcher a droit à un bandeau (même en Ne pas
  déranger ; un toucher ouvre Options › Radio LoRa) et à une ligne sous
  Connexion, avec son identifiant USB : pas un port série (clavier, clé USB,
  hub), puce USB-série (CP210x, CH34x, FTDI, PL2303) pas encore prise en
  charge, ou carte qui ne répond pas en compagnon MeshCore (firmware
  Bluetooth, répéteur…).
- **AUTOMATIQUE revient au port Grove** quand la carte USB ne peut pas
  marcher, au lieu de rester sans radio.
- **Démarrage sécurisé.** Un démarrage qui ne finit pas n'oblige plus à
  sortir la microSD (14/12 : le texte grand bloquait la 0.9.29 sur l'écran
  de démarrage, à chaque démarrage). Un démarrage qui n'avance plus pendant
  20 s redémarre tout seul ; après deux démarrages ratés de suite, les
  réglages du dernier démarrage réussi reviennent (les autres sont gardés
  dans core5/config/prefs.bad.txt) et un bandeau le dit ; après quatre, la
  Tab5 revient au programme précédent, une fois. Un démarrage est réussi
  30 s après « prêt », ou quand on touche REDÉMARRER dans les Options.

### Mineur
- README : « Unit C6L uniquement » devient « Unit C6L sur le port Grove ;
  compagnons USB en essai », avec les cartes qui devraient marcher.
- Packs de langue : 1119 textes (français et espagnol, aussi intégrés).

## 0.9.30 — 14/12/2026

### Majeur
- **Les mises à jour suivent ton choix.** Rechercher les mises à jour
  automatiquement coupé : aucune vérification seule, ni bandeau, ni
  pastille (RECHERCHER marche toujours). Proposer aussi les versions bêta
  coupé : seules les versions officielles sont annoncées, et une bêta
  trouvée avant n'est plus affichée. Rallumer l'un des deux redemande à
  GitHub dans les secondes qui suivent, au lieu du lendemain.
- **Plus tôt :** la vérification automatique part 3 s après l'arrivée
  d'Internet (10 s en 0.9.29, une minute avant).

### Mineur
- Tests : un message de canal de la radio simulée ne compte plus comme un
  bandeau de mise à jour inattendu (l'échec vu une fois sous charge).

## 0.9.29 — 14/12/2026

### Majeur
- **Nouvelle version : une pastille sur toutes les pages.** La
  vérification automatique part 10 s après l'arrivée d'Internet (Wi-Fi
  connecté), au lieu d'une minute après le démarrage, puis une fois par
  jour. Une nouvelle version allume une icône de mise à jour avec une
  pastille rose à côté de l'heure et une pastille rose sur Options, sur
  toutes les pages et en Ne pas déranger (sans bruit), jusqu'à son
  installation ; toucher l'icône ouvre Options › Mise à jour et à propos.
  Le bandeau, retenu par un bandeau de message ou Ne pas déranger, arrive
  dès qu'il peut (avant, il était perdu) et dit qu'INSTALLER l'apporte par
  le Wi-Fi.
- **Deux radios : plus de fausses alertes.** Sans rien sur le port Grove,
  la ligne ouverte capte du bruit, que la vérification de la 0.9.28 prenait
  de temps en temps pour une radio. Seule la réponse exacte à sa question,
  dans les 2 s, compte désormais. Une courte coupure USB n'oublie plus une
  radio entendue sur le Grove.

### Mineur
- Journal : `two radios: the USB one is gone, the Grove port is used again`
  au lieu d'un trompeur `no radio answers any more` quand la radio USB
  disparaît.
- Packs de langue : 1111 textes (français et espagnol, aussi intégrés).

## 0.9.28 — 14/12/2026

### Majeur
- **Deux radios branchées : une alerte.** Quand une radio du port USB-A est
  utilisée, la Tab5 demande toutes les 10 s au port Grove si une radio y est
  encore (rien ne part sur les ondes). Si elle répond : un bandeau, même en
  Ne pas déranger, et une ligne dans Options › Radio LoRa › Module radio,
  jusqu'à ce qu'elle soit débranchée. Deux radios n'abîment rien, mais celle
  restée sur le Grove garde sa propre identité et ses messages ne
  s'affichent plus.

### Mineur
- Radar de l'accueil : avec cinq nœuds sans position connue (et d'autres
  nombres), l'un tombait d'un cheveu hors du disque et le radar refusait de
  se dessiner (vu avec la Heltec T096).
- `core5_log.py` : ENVOYER PAR USB touché pendant un enregistrement : les
  fichiers de la microSD sont aussi rangés (avant, ils restaient seulement
  dans l'enregistrement).
- Packs de langue : 5 nouveaux textes (français et espagnol, aussi
  intégrés).

## 0.9.27 — 14/12/2026

### Majeur
- **Français et espagnol intégrés** : l'assistant de mise en route propose
  English, Français et Español dès le tout premier démarrage, sans pack sur
  la microSD ni Wi-Fi. Un pack sur la microSD passe devant s'il est aussi
  récent que les textes du firmware, ou plus (METTRE À JOUR en récupère
  toujours un).
- **Correctif : un redémarrage depuis les Options n'annule plus une mise à
  jour.** RESTART dans les 30 premières secondes d'une nouvelle version (pour
  un pack de langue, par exemple) comptait comme un échec, et la Tab5
  revenait à la version précédente. La nouvelle version est d'abord gardée.

### Mineur
- microSD : une carte qui répond mais ne démarre pas (vu après un
  redémarrage logiciel) a droit à un second essai avant que la Tab5 passe sur
  sa mémoire interne.
- Journal série : `language: fr pack (built in)` ou `(microSD)`, et ce qui
  a demandé un redémarrage (`restart asked: RESTART, Keyboard and language`…).

## 0.9.26 — 14/12/2026

### Majeur
- **Radio MeshCore par USB (à essayer)** : un compagnon MeshCore avec le
  firmware compagnon *USB*, branché sur le port USB-A de la Tab5, fonctionne
  comme le Unit C6L sur le port Grove. Options › Radio LoRa › Module radio ›
  Connexion : AUTOMATIQUE (l'USB si un compagnon y est branché, sinon le port
  Grove), GROVE ou USB. Première carte à essayer : Heltec Mesh Node T096.
- **Texte grand** : Options › Écran et verrouillage › Affichage › Taille du
  texte, NORMAL ou GRAND. Les grandes lettres sont dessinées nettes à leur
  taille (corps 30 px, menus 27 px, petites lignes de 13 à 18 px), pas
  agrandies ; la barre de gauche s'élargit et les raccourcis d'Options
  passent sur deux lignes. S'applique après un redémarrage (bouton
  REDÉMARRER).
- **Signaler un problème** dans Options › Diagnostic : le QR code de la
  page de signalement, son adresse et la marche à suivre.
- **Correctif : plus de transferts d'écran perdus.** La cause des lignes
  « transfer lost (PPA …) » : le bogue matériel DIG-734 du PPA, qu'ESP-IDF
  5.5.6 ne contournait que pour les zones non tournées. CORE5 embarque la
  correction parue depuis dans ESP-IDF.

### Mineur
- Environ 33 Ko de RAM interne rendus (grands tampons et piles des tâches
  USB et GPS désormais en PSRAM).
- Les textes disent « module radio » au lieu de « Unit C6L » là où les deux
  radios conviennent.
- Journal série : la liaison radio choisie (`radio link: …`), la taille du
  texte, et pour un transfert d'écran perdu si sa zone a la forme DIG-734.
- Packs de langue : nouveaux textes en français et en espagnol.

## 0.9.25 — 14/12/2026

Une version de test : la première mise à jour téléchargée par la 0.9.24,
dont le programme tourne depuis la PSRAM.

### Mineur
- Vérifie sur la Tab5 si les éclairs bleu-cyan pendant INSTALLER ont
  disparu.
- Journal série au démarrage : où tourne le programme (`program in the
  PSRAM: flash writes keep the cache on`).
- Confirmé sur la Tab5 (14/12) : plus aucun éclair pendant une mise à jour.
- README et documentation : une section **Signaler un problème**, un bouton
  vers la page de signalement, et un lien vers elle dans la barre du haut du
  site de documentation.
- **CORE5 sur M5Burner** : installation en un clic
  (https://burner.m5stack.com/KJ5AVE), en premier dans le README et la
  documentation. M5Burner efface toute la mémoire : il ne sert qu'à la
  première installation ; chaque mise à jour passe par le Wi-Fi et garde les
  réglages.
- Documentation : chaque commande existe pour **Windows (PowerShell), macOS
  et Linux**, avec un sélecteur sur le site (retenu) et trois blocs
  repliables sur GitHub.
- `core5_log.py` trouve la Tab5 tout seul aussi sous Windows et macOS (`-p`
  marche toujours).

## 0.9.24 — 13/12/2026

### Majeur
- **Plus d'éclairs bleu-cyan pendant une écriture en flash** (la mise à jour
  surtout) : le programme tourne maintenant depuis la PSRAM, et une écriture
  en flash ne coupe plus l'écran de son image. À confirmer sur la Tab5 à
  partir de la prochaine mise à jour (0.9.24 → suivante) : un téléchargement
  exécute le code de la version déjà installée.
- **EFFACER LES JOURNAUX ENVOYÉS** (Options › Diagnostic, après ENVOYER PAR
  USB, avec CONFIRMER) : retire de la microSD exactement les fichiers
  envoyés ; un fichier réécrit depuis reste.

### Mineur
- ENVOYER PAR USB envoie l'image du lecteur QR (`qr_vue.bmp`) intacte
  (base64) ; elle arrivait abîmée en 0.9.22 et 0.9.23.
- `core5_log.py --sd` n'enregistre pas une seconde fois un fichier déjà reçu
  (`~/core5-logs/received.txt`) et dit lesquels il a passés.
- La page de signalement laisse les images hors du rapport.
- Journal série : le redémarrage après une mise à jour ne dit plus
  « (language) ».
- 4 textes traduits (français, espagnol).

## 0.9.23 — 13/12/2026

### Mineur
- Pendant une mise à jour (téléchargement, vérification de la signature,
  jusqu'au redémarrage), l'écran reste allumé : ni écran de veille, ni mise
  en veille, ni verrouillage. Ensuite, les délais repartent de la fin.
- Les corrections de la 0.9.22 pour INSTALLER (barre, plus d'éclair cyan)
  agissent à partir du téléchargement de cette version : un téléchargement
  exécute le code de la version déjà installée.

## 0.9.22 — 13/12/2026

Les corrections après la première mise à jour par le Wi-Fi, et une façon plus
simple de signaler un problème.

### Majeur
- **Page de signalement** : [pierre747.github.io/Core5/report](https://pierre747.github.io/Core5/report/)
  enregistre le journal de la Tab5 par USB dans Chrome, Edge ou Opera, ne
  garde que la version, les avertissements, les erreurs et le rapport de
  plantage, masque noms, adresses et clés, et te laisse télécharger le
  rapport ou ouvrir un ticket GitHub prérempli. Rien ne sort du navigateur
  tout seul.
- **Journaux de la microSD par USB** : Options › Diagnostic › ENVOYER PAR
  USB, lus par la page de signalement ou par `python3 core5_log.py --sd`,
  sans retirer la carte.
- **Barre de progression** de la mise à jour dans Options › Mise à jour et à
  propos.

### Mineur
- INSTALLER : l'écran ne clignote plus en cyan à chaque pourcent
  (téléchargement et rafraîchissement de l'écran se relaient ; moins de
  rafraîchissements). À confirmer sur d'autres Tab5.
- Le texte du téléchargement avance tous les 5 %, la barre à chaque pourcent.
- 4 textes traduits (français, espagnol).

## 0.9.21 — 13/12/2026

La première version qui s'installe par le Wi-Fi, depuis la 0.9.20.

### Majeur
- **Effacement d'urgence** : Options › Écran et verrouillage › MAINTENIR
  POUR TOUT EFFACER, puis EFFACER. Retire tous les contacts et répéteurs du
  Unit C6L, puis l'historique des messages, les positions entendues, les mots
  de passe Wi-Fi, les clés de carte, les sauvegardes, les journaux et le
  cache de carte (microSD et mémoire de la Tab5), puis redémarre. Réglages,
  code PIN, packs de langue et cartes permanentes restent.
- **Assistant de mise en route** au tout premier démarrage : langue, nom du
  nœud, préréglage radio de la région, code PIN facultatif ; chaque étape
  peut être passée. Les réglages d'une version précédente comptent comme
  faits : il ne s'affiche pas lors d'une mise à jour.

### Mineur
- Documentation et README : CORE5 ne fonctionne pour l'instant qu'avec le
  M5Stack Unit C6L sur le port Grove (pas de compagnon MeshCore en Bluetooth
  ni en USB).
- Le nettoyage des contacts inactifs passe les nœuds que la radio ne garde
  pas au lieu de s'arrêter.
- Site de documentation : actions GitHub sur Node.js 24 (checkout v5,
  upload-pages-artifact v5).
- 30 textes traduits (français, espagnol).

## 0.9.20 — 13/12/2026

Première Release GitHub publique.

### Majeur
- **Mise à jour sans ordinateur** : Options › Mise à jour et à propos ›
  **INSTALLER** (puis CONFIRMER) télécharge la nouvelle version par le Wi-Fi,
  vérifie sa signature RSA-3072 et redémarre dessus. Une barre suit
  l'avancement ; une version non signée par la clé de CORE5, abîmée ou venue
  d'ailleurs est refusée sans rien changer.
- **Retour automatique** : une nouvelle version démarre « à l'essai » ; si
  elle n'atteint pas les écrans, la Tab5 revient à la précédente au
  démarrage suivant. Elle est gardée après 30 s sans souci.
- **À flasher une fois par USB, avec l'image complète** : la mémoire de la
  Tab5 passe à deux places de 6 Mo pour le programme. Réglages, clés et
  historique restent (la zone de stockage ne bouge pas).

### Mineur
- Le journal série dit au démarrage quelle place tourne, si la version est
  à l'essai et si une version a été refusée ; l'installation y est suivie
  par quarts.
- Le paquet de version contient `ota_data_initial.bin` (dans `flash_args`)
  et `signer.fish`, qui signe le programme avant le flash et la
  publication. Aucun eFuse n'est touché.
- Mise à jour : SEARCH est grisé pendant une installation ; le lien du
  fichier doit être exactement celui de la Release de `Pierre747/Core5`
  (6 Mo au plus).
- Écran de démarrage : un long détail reste sur une ligne, toutes les étapes
  ont la même hauteur.
- Documentation : un README court avec une bannière et une visite animées,
  la documentation complète dans `DOCUMENTATION.md` et
  `DOCUMENTATION.fr.md`, et un site pour elle (thèmes clair et sombre,
  anglais et français), publié par GitHub Pages depuis `main`.

## 0.9.19 — 13/12/2026

### Majeur
- **Écran de démarrage** : le losange CORE5, la version et une ligne par
  étape du démarrage (écran, stockage, haut-parleur, clés, module Wi-Fi,
  écrans, historique des messages, GPS, radio LoRa), verte quand c'est
  fait, ambre quand la Tab5 continue sans. L'écran s'allume environ 2 s plus
  tôt qu'avant.
- **Options › Stockage et sauvegardes › Contenu** : ce que CORE5 garde sur
  la microSD (ou dans la mémoire de la Tab5), par type, avec la place libre.
  VIDER (cache de carte), EFFACER (journaux) et GARDER LA DERNIÈRE
  (sauvegardes), chacun derrière CONFIRMER. La mesure tourne en arrière-plan :
  l'écran ne se fige jamais.
- **Correctif : les anciens messages ne comptent plus comme nouveaux au
  démarrage.** Les messages remis par l'historique reviennent lus : ni
  pastille, ni bandeau, ni carillon.

### Mineur
- Correctif : VIDER LE CACHE de la carte vide aussi les tuiles
  OpenStreetMap et garde le compteur du quota quotidien Geoapify.
- Journal série : vérifie au démarrage que les « underrun » de l'écran
  peuvent y apparaître ; note chaque page ouverte et toute image de plus de
  250 ms (enquête sur un bref éclair cyan).
- Packs de langue : 43 nouveaux textes en français et en espagnol.

## 0.9.18 — 13/12/2026

### Majeur
- La pastille rose des non-lus est sur les trois cartes de Messages :
  CHANNELS, DM et ROOMS.

### Mineur
- Journal série : dit quand les messages d'un canal reviennent de
  l'historique.

## 0.9.17 — 13/12/2026

### Majeur
- La carte DM compte les conversations, comme CHANNELS et ROOMS ; les
  messages directs non lus s'affichent dans une pastille rose à côté.

### Mineur
- Journal série : ce que l'historique garde juste avant un redémarrage.
- Un pack de langue n'est signalé comme ancien que si des textes ont été
  ajoutés depuis.

## 0.9.16 — 13/12/2026

### Majeur
- **Historique des messages gardé** après un redémarrage, une mise à jour ou
  une coupure : un fichier chiffré par conversation (AES-256-GCM, lisible
  seulement par cette Tab5), sur la microSD ou dans la mémoire de la Tab5.
- **200 messages par conversation** (au lieu de 20) ; 50 affichés, le bouton
  du haut en charge 50 de plus.
- **Bouton METTRE À JOUR pour les packs de langue** déjà sur la carte ; un
  pack plus ancien que le firmware est signalé.

### Mineur
- Jauges de mémoire redessinées seulement quand un pourcentage change.

## 0.9.15 — 13/12/2026

### Majeur
- **Jauges de mémoire** dans Options › Diagnostic : Tab5 (RAM interne,
  PSRAM, stockage interne) et microSD.

### Mineur
- Journal série : si un trace-route est revenu, et pourquoi il n'est pas
  parti.

## 0.9.14 — 13/12/2026

### Majeur
- **Trace-route** depuis la fiche d'un nœud : chaque saut par son nom, avec
  son SNR.
- **500 nœuds** gardés au lieu de 32, comme la liste de contacts de la radio
  compagnon.
- **Messages directs plus fiables** : jusqu'à 3 envois, le dernier en flood,
  puis renvoi quand le contact est entendu.
- **Recherche dans les Contacts** par nom ou début de clé.

## 0.9.13 — 13/12/2026

### Mineur
- Correctif : retirer la microSD en marche figeait Options › Stockage. La
  carte est maintenant vérifiée chaque seconde, lâchée quand elle part,
  reprise quand elle revient.
- Sauvegardes trouvées en une seule lecture du dossier.

## 0.9.12 — 13/12/2026

### Mineur
- Correctif : la rotation de l'écran par le PPA est mise en pause pendant
  que la caméra du lecteur QR filme (elle pouvait rester bloquée pour toute
  la session).
- Réponse de GitHub en anglais dans le journal, quelle que soit la langue.

## 0.9.11 — 12/12/2026

### Majeur
- **Fonctionne sans microSD** : réglages, code PIN, clés API, mots de passe
  Wi-Fi, packs de langue et courbe de batterie sont gardés dans la mémoire
  interne de la Tab5 (3,9 Mo). Avec une carte, la carte reste la référence.

## 0.9.10 — 12/12/2026

### Mineur
- Titres et cartes de Messages, Contacts, Options et Carte traduits par les
  packs.
- Correctif : plus d'écran cyan au redémarrage.

## 0.9.9 — 12/12/2026

### Majeur
- **Interface en anglais américain** par défaut (clavier QWERTY, horloge
  12 h).
- **Packs de langue français et espagnol**, téléchargés depuis les Options
  sur la microSD et appliqués au redémarrage suivant.

### Mineur
- ñ ¿ ¡ dans toutes les polices ; journal série en anglais.
- Sauvegardes et journaux renommés `core5-backup-NNN.txt` et
  `core5-log-NNN.txt` (les anciens noms sont toujours lus).

## 0.9.8 — 12/12/2026

### Majeur
- **Ne pas déranger programmé** (22:00–07:00 par défaut).
- **Fuseau horaire automatique** d'après la position.
- **Courbe de batterie** sur 24 h, avec l'autonomie estimée.
- **Code PIN** au démarrage et au déverrouillage (4 à 6 chiffres, gardé
  sous forme d'empreinte).

## 0.9.7 — 12/12/2026

### Mineur
- Correctif : clics au toucher perdus après une pause.
- Correctif : un PPA bloqué est relancé de plus en plus rarement au lieu de
  toutes les 15 s.

## 0.9.6 — 12/12/2026

### Majeur
- **Clic au toucher** : un petit son sec, distinct des carillons (coupé par
  défaut).

## 0.9.5 — 12/12/2026

### Majeur
- **Pincer pour zoomer** sur la carte ; élan quand on lâche un glissement.

### Mineur
- Deux doigts ne pointent plus de position et n'ouvrent plus de fiche.

## 0.9.4 — 12/12/2026

### Majeur
- **Une carte sans aucune clé** : OpenStreetMap sombre et clair.
- **Position approximative sans clé** (FreeIPAPI).

### Mineur
- Journal série : pourquoi la position approximative n'est pas demandée.
- Le PPA est repris après chaque transfert perdu.

## 0.9.3 — 12/12/2026

### Mineur
- Correctif : la 0.9.2 ne démarrait pas (suivi mémoire par tâche d'ESP-IDF
  retiré).

## 0.9.2 — 12/12/2026

### Majeur
- **Carte plus fluide** : dessinée une fois par vue, case par case ; noms
  masqués pendant un glissement.
- **Position approximative** d'après l'adresse Internet quand il n'y a pas
  de GPS.

### Mineur
- RAM interne rendue (connexions inactives fermées, piles des fils en
  PSRAM).
- La tâche de l'écran passe avant le travail de fond.
- « GPS EN RECHERCHE » au lieu d'un « 0 SAT. » trompeur.

## 0.9.1 — 12/12/2026

### Majeur
- Témoins dans la barre d'état : Ne pas déranger (cloche barrée) et Hors
  ligne (nuage barré) à côté de l'heure.

### Mineur
- L'interface agrandie à 125 % de la 0.9.0 est retirée (trop crénelée).

## 0.9.0 — 12/12/2026

### Majeur
- **Sons des notifications** par le haut-parleur de la Tab5 (message,
  nouveau contact, nouvelle version).
- **Vérification automatique des mises à jour** sur les Releases GitHub.
- **Radar à positions réelles** sur l'Accueil : les 12 nœuds entendus le
  plus récemment, à leur vrai cap et leur vraie distance.

## Avant la 0.9.0

Les bêtas 0.5 à 0.8.4 (décembre 2026) ont mené le firmware d'un essai d'écran
avec des données simulées à un client MeshCore complet : Wi-Fi par l'ESP32-C6
de la Tab5, lien avec le Unit C6L (contacts, canaux, rooms, répéteurs,
capteurs), carte avec les nœuds MeshCore, QR codes, Options en tuiles (0.7.0)
et options MeshCore (0.8.0). Le détail de chaque version est dans
[docs/FIRMWARE_TAB5.md](docs/FIRMWARE_TAB5.md).
