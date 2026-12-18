# Modèle de données et simulation déterministe

Le modèle (`src/app/meshcore_model.*`) est l'état applicatif de CORE5 :
nœuds, conversations, messages, liaison radio, réglages LoRa. Tous les écrans
le lisent. Sur la Tab5, il est rempli par le protocole compagnon MeshCore
(radio USB, Bluetooth ou Grove, `src/app/meshcore_companion.*`) ; dans le
simulateur et les tests, par le fournisseur de simulation reproductible
décrit ici (`src/app/meshcore_sim.*`), qui sert aussi aux images de la
documentation (`tests/capture_docs.c`).

*Cette page date de l'étape B1 (la première version du modèle) ; le code et
ses en-têtes font foi pour ce qui a été ajouté depuis (chemins, Bluetooth,
statut des nœuds, trace-route).*

## Organisation

| Fichier | Rôle |
| --- | --- |
| `src/app/meshcore_model.c/.h` | État applicatif : configuration radio, état de liaison, nœud local, nœuds entendus, journal d'événements, abonnements |
| `src/app/meshcore_sim.c/.h` | Fournisseur de simulation : scénarios A à H, graine, pause, réinitialisation, injection |
| `src/ui/meshcore_statusbar.c/.h` | Barre d'état : heure, Wi-Fi, batterie, lus dans le modèle |
| `src/ui/meshcore_sim_driver.c/.h` | Avance la simulation depuis un minuteur LVGL |
| `tests/test_meshcore_model.c` | Validation, bornes, événements, abonnements, scénarios et déterminisme |

Les deux modules sont en C99 pur, sans LVGL ni allocation dynamique, compilés
dans la bibliothèque CMake `meshcore_app`. Ils sont placés dans `src/app/`
plutôt que `src/ui/`, car ils ne contiennent aucun code graphique et seront
partagés par le simulateur et le firmware.

## Principes

- **Mémoire bornée.** L'appelant possède un `meshcore_model_t` (stockage
  statique recommandé) : 32 nœuds au plus, 16 événements, 4 abonnés. Environ
  2,8 Kio sur l'hôte 64 bits. Quand la table est pleine, le nœud entendu le
  moins récemment est remplacé.
- **Entrées validées.** Chaque écriture valide toute l'entrée avant de modifier
  quoi que ce soit : UTF-8 strict sans caractère de contrôle pour les noms
  (32 octets au plus), plages radio (150–960 MHz, bandes passantes LoRa,
  SF 5–12, CR 4/5–4/8, puissance −9 à 22 dBm), coordonnées, batterie, RSSI/SNR.
  Ces règles serviront aux futurs paquets radio.
- **Valeurs inconnues explicites.** Chaque information optionnelle porte son
  indicateur (`has_signal`, `has_location`, `has_battery`, configuration radio
  absente, nom vide). L'interface pourra afficher « — » au lieu d'inventer.
- **Position jamais estimée.** Seule la position annoncée par un nœud est
  stockée. Le modèle ne contient ni direction ni distance.
- **Notifications synchrones.** Chaque modification incrémente une révision et
  appelle les abonnés sur le thread de l'interface. Un abonné ne peut pas écrire
  dans le modèle : ces écritures imbriquées sont refusées.
- **Horloge fournie par l'appelant.** Les âges utilisent une soustraction non
  signée et supportent le retour à zéro de l'horloge.

## État de l'appareil et barre d'état

Le modèle porte aussi l'état du Tab5 lui-même : heure locale, Wi-Fi (état et
RSSI, uniquement une fois connecté) et batterie (niveau, charge, câble détecté). La barre du
haut l'affiche : **CORE5** à gauche, l'heure au centre, le Wi-Fi à trois arcs et
la batterie avec son pourcentage à droite. Chaque valeur inconnue s'affiche
comme telle (`--:--`, `—`, icônes grisées). Seule la bande supérieure est
redessinée, et seulement quand une valeur affichée change.

Paliers du Wi-Fi : 3 arcs à partir de −60 dBm, 2 à partir de −70 dBm, 1 en
dessous. Batterie faible : 15 % ou moins, hors charge. Un éclair s'affiche dans
la batterie dès qu'un câble est détecté, qu'elle charge ou qu'elle soit pleine.

Dans le simulateur de bureau, l'heure est celle de l'ordinateur ; le Wi-Fi et
la batterie sont simulés (la batterie perd 1 % toutes les 6 minutes ; le
scénario C est branché, en charge puis plein ; le scénario D commence à 18 % ; le scénario G n'a
ni heure, ni Wi-Fi, ni batterie). Le pied de page continue d'indiquer que les
données sont fictives. Le pilote `src/ui/meshcore_sim_driver.c` fait avancer la
simulation toutes les 250 ms depuis un minuteur LVGL.

## Radar SITREP de l'Accueil

Le module radar s'appelle désormais « SITREP ». Après une annonce envoyée
(ANNONCER, ADVERTISE) ou une découverte terminée, les nœuds entendus le plus
récemment (12 au plus) deviennent des contacts radar, comme des pistes
navales : un indicatif « RPT-4021 » (type CLT, RPT, ROOM, SNS, puis un numéro
tiré de la clé), puis le nom en capitales (ou la clé tant qu'il est inconnu).
Ils apparaissent l'un après l'autre, 2 à 4 à la fois, chacun 4,5 à 8,5 s, à
une place tirée au hasard ; deux contacts ne se superposent pas, leurs
étiquettes non plus. Chaque contact a un éclat d'acquisition, un cadre de
cible, un trait de rappel et son étiquette, puis s'efface. C'est purement
visuel : ni direction ni distance réelles ; la Carte les placera plus tard.

## Sous-titre des pages

La ligne sous le titre (Accueil, Messages, Contacts, Carte, Options, par
exemple « LIVE NETWORK TELEMETRY // … ») se déchiffre à l'ouverture : les
lettres et chiffres brouillés se fixent de gauche à droite en 0,6 s, juste
après le titre ; espaces et « // » ne bougent pas. Ensuite, toutes les 0,6 à
1,8 s, une rafale de 3 à 6 images (35 à 80 ms chacune) : la ligne est
découpée en 3 à 7 bandes horizontales décalées de côté (10 px au plus, une
bande parfois arrachée jusqu'à 18 px), avec jusqu'à trois traits fins et
souvent une copie fantôme. Même police, même couleur, jamais d'autre
teinte ; le texte lui-même ne change pas. Seul ce libellé est
redessiné, et seulement quand l'image change. La ligne est masquée en
320 × 480.

## Cartes radio de l'Accueil

Les quatre cartes de l'Accueil affichent la configuration radio du modèle :
fréquence (MHz, au kHz près), spreading factor, coding rate et bande passante
(kHz, sans zéros inutiles : 62.5, 125, 31.25). Une configuration absente ou
invalide s'affiche « — ». L'écran Options écrira cette configuration ; en
attendant, la simulation fournit le préréglage EU/UK Narrow
(869.618 MHz, SF8, 4/8, 62.5 kHz).

## Écran Messages

### Encadrés et liste

| Encadré | Contenu |
| --- | --- |
| CHANNELS | Nombre de canaux configurés, canal public compris |
| DM | Messages directs non lus |
| ROOMS | Nombre de salons (room servers) listés |

Le chiffre est centré dans l'encadré, et « non lus » est centré sur la hauteur
des chiffres. Valeur inconnue : « — », sans unité. Les encadrés servent aussi de
filtres : un toucher affiche sous eux la liste des conversations de ce type (DM
au départ), de la plus récente à la plus ancienne, avec l'aperçu du dernier
message, son heure et une pastille de non-lus.

### Tout lu et canaux

L'en-tête de Messages porte deux boutons, comme DISCOVER/ADVERTISE dans
Contacts :

- **TOUT LU** n'apparaît que s'il reste des messages non lus. Il les marque
  lus sur cet appareil : MeshCore n'a pas d'accusé de lecture.
- **+ CANAL** ouvre « Ajouter un canal », avec cinq choix :

| Choix | Clé | Remarque |
| --- | --- | --- |
| Scanner un QR code (en tête, icône d'appareil photo) | celle du QR lu | ouvre le viseur de « Scanner un QR code » (voir Contacts) : un canal → REJOINDRE |
| Public | clé connue de tous `8b3387e9c5cdea6ac9e5edbaa115cd72` | proposé seulement s'il manque |
| #hashtag | 16 premiers octets de SHA-256(« #nom ») | nom en minuscules, chiffres et tirets ; lisible par qui connaît le nom |
| Rejoindre un canal privé | 32 caractères hexadécimaux saisis | clavier hexadécimal pour la clé |
| Créer un canal privé | 16 octets aléatoires (`meshcore_random_fill`) | le QR code s'affiche tout de suite pour inviter les membres |

La demande suit le schéma habituel (`meshcore_model_request_channel`, prise
par le fournisseur, résultat). La radio la reçoit par `CMD_SET_CHANNEL`
(index, nom sur 32 octets, clé sur 16), dans le premier emplacement libre
(40 sur le C6L). Le formulaire refuse sur place une clé invalide, un canal
déjà présent ou une liste pleine, et affiche l'échec de la radio. Une fois
le canal ajouté, il s'ouvre. Pour partager un canal, son QR code
(`meshcore://channel/add?name=…&secret=<32 hex>`) est à un geste :
**PARTAGER** (pictogramme QR, seul en 320 × 480) dans l'en-tête de sa
conversation, ou l'appui long sur sa ligne, « Partager le canal (QR) ». Les
DM et les rooms n'ont pas ce bouton.

### Connexion à un salon

Un salon (room) se lit et s'écrit après une connexion (`CMD_SEND_LOGIN`). Tant
que la conversation n'est pas connectée, la barre de saisie devient sa
connexion : champ de mot de passe masqué (15 octets au plus, comme MeshCore ;
vide pour l'accès invité), bouton **CONNEXION**, et une ligne sous l'en-tête
qui dit quoi faire, puis « Connexion au salon… », puis le refus éventuel. Une
fois connecté, c'est une barre de saisie normale. Le mot de passe est effacé
du modèle dès que le fournisseur l'a pris. Les salons préchargés par le
simulateur sont connectés, comme après une session précédente ; un salon
ouvert depuis Contacts ne l'est pas.

### Supprimer l'historique

Un appui long sur une conversation de la liste (canal, DM ou salon) propose
« Supprimer l'historique ». Une confirmation suit (« Annuler » ou « Effacer »)
avec le nombre de messages concernés. Un toucher hors du menu, un changement de
filtre ou d'onglet le referme sans rien effacer. L'effacement ne touche que cet
appareil, comme le rappellent le menu et la confirmation : MeshCore ne peut rien
effacer chez les autres membres, ni sur le serveur d'un salon. La conversation
reste listée, avec « Aucun message » et un compteur de non-lus remis à zéro. Un
message encore en cours d'envoi est aussi effacé : le fournisseur ne retrouve
plus son identifiant et l'abandonne (`meshcore_model_clear_conversation`).

Comme un relâchement après un appui long déclenche aussi un `CLICKED` dans
LVGL, une conversation s'ouvre sur `SHORT_CLICKED`.

### Supprimer la conversation

Le même menu propose ensuite de supprimer la conversation elle-même, avec
une confirmation qui dit ce qui disparaît :

| Type | Menu | Effet dans le module radio |
| --- | --- | --- |
| Canal | Supprimer le canal | emplacement vidé : `CMD_SET_CHANNEL` (index, nom vide, clé nulle) |
| DM | Retirer le contact | `CMD_REMOVE_CONTACT` avec la clé complète, retrouvée par le fournisseur à partir du préfixe |
| Room | Retirer la room | idem : la room est un contact du module |

La demande suit le schéma habituel (`meshcore_model_request_remove`, prise,
`meshcore_model_remove_result`). La conversation, son historique et, pour un
DM ou une room, le nœud de la liste Contacts ne disparaissent qu'après la
confirmation du module ; le modèle les retrouve par l'emplacement du canal
ou la clé du contact, les index ayant pu bouger. Sans module, la demande
échoue et la conversation reste. Un contact retiré peut revenir par l'ajout
automatique s'il s'annonce à nouveau ; un canal se rejoint par son nom et sa
clé, ou son QR code. En 320 × 480, la phrase « Sur cet appareil uniquement »
du menu est masquée (trois actions) ; la confirmation de l'historique la
garde.

### Conversation

Toucher une conversation l'ouvre sur toute la page. La barre CORE5, le menu de
gauche et la ligne du bas restent visibles. On y trouve le bouton Retour, le
nom et l'état du lien, puis les bulles avec leur ligne d'état. La zone de saisie
et le clavier AZERTY (majuscule unique, chiffres et accents) sont en bas.
Quitter l'onglet referme la conversation. Un message qui arrive dans la
conversation ouverte est marqué lu juste après, par une minuterie : un
écouteur du modèle n'a pas le droit d'écrire.

| État d'un message | Ligne affichée |
| --- | --- |
| Reçu | heure • direct / 1 saut / N sauts |
| En attente de la radio | heure • envoi… |
| Message direct transmis, accusé attendu | heure • envoyé ✓ |
| Message direct acquitté | heure • reçu ✓✓ |
| Canal ou salon transmis (définitif) | heure • diffusé ✓ / envoyé au salon ✓ |
| Sans accusé | heure • non reçu • appui long pour renvoyer |

Les tics suivent les SMS : un tic quand le message a quitté la radio, deux tics
quand le destinataire d'un message direct l'a acquitté. MeshCore n'a pas
d'accusé de lecture : pas d'état « lu ».

Au-delà d'une tentative, « • N essais » s'ajoute. L'heure vient de l'horloge de
l'appareil : « hier 18:36 », « il y a 3 j », ou un âge si l'horloge est inconnue.

### Compatibilité MeshCore

- **Aucune modification ni suppression.** Un message parti par radio ne se
  rappelle pas : la seule action proposée est **Renvoyer**, par appui long sur
  un message à soi resté sans accusé.
- **Limites en octets.** `MAX_TEXT_LEN` vaut 160 octets (10 blocs AES). Un
  message direct ou de salon est limité à 158 octets, car au-delà de la
  3e tentative MeshCore refuse plus de 158 octets. Un message de canal porte
  « nom : texte » dans ces 160 octets et MeshCore coupe l'excédent : la limite
  est donc de 160 − (nom + 2). Les lettres accentuées comptent 2 octets. Le
  compteur affiche les octets utilisés, et une saisie qui dépasse est refusée.
- **Accusés.** Seul un message direct est acquitté (deux tics). Un canal ou un
  salon s'arrête à un tic, « diffusé » / « envoyé au salon » : aucun accusé
  n'existe. Il n'y a pas d'accusé de lecture.

### Côté modèle

Le modèle contient au plus 10 conversations de 20 messages chacune, le plus
ancien étant écarté. Les textes sont en UTF-8 strict, sans caractère de
contrôle : le futur lien radio devra remplacer un retour à la ligne avant
d'écrire. L'interface met un message en file avec
`meshcore_model_send_message`. Le fournisseur le prend avec
`meshcore_model_take_outgoing`, puis rend son verdict avec
`meshcore_model_message_result` : SENT à la transmission, puis, pour un message
direct, DELIVERED (accusé) ou FAILED (délai dépassé). Les non-lus viennent des conversations ;
`meshcore_model_push_event` ne fait que journaliser.

La simulation charge les conversations de la maquette de référence : canaux
« Public » et « Équipe secours », DM avec « Portable Alpha » (2 non lus) et
« Base Atelier » (un message non reçu), salon « Salon Atelier ». Les envois sont
transmis 0,4 s plus tard (un tic), et un message direct est acquitté ou
abandonné à 1,4 s. Les accusés se perdent avec `meshcore_sim_set_ack_loss`,
dans le scénario F (tous) et dans le scénario D (environ 30 %). Sans module
connecté, un envoi échoue.

**Raccourci du simulateur : F2** bascule la perte des accusés des messages
directs pour essayer « Renvoyer ». Le titre de la fenêtre indique l'état en
cours, et le terminal confirme chaque bascule. Le Tab5 n'a pas ce raccourci.

## Écran Contacts : Discover et Advertise

Deux boutons animés sont placés dans l'en-tête, entre le titre CONTACTS et
l'indicateur « MODULE CONNECTÉ ». Ils restent toujours visibles, près de l'état
de la radio. Dans la disposition 320 × 480, ils terminent la ligne du titre et
l'indicateur passe dessous.

Les trois encadrés comptent les types de nœuds MeshCore connus : **CLIENTS**
(compagnons), **RÉPÉTEURS** et **ROOMS**, avec le nombre centré comme dans
Messages. Un toucher filtre la liste ; toucher de nouveau l'encadré choisi
réaffiche tous les nœuds, capteurs compris.

Dans le module, une bande d'état suit les deux actions ; un point s'allume
pendant qu'une action tourne. En dessous vient la liste des nœuds entendus :
ceux qui ont répondu à la dernière découverte passent en tête, triés par SNR,
avec le badge « À PORTÉE ». Le menu de portée de l'annonce s'ouvre sous le
bouton ADVERTISE.

| Bouton | Action MeshCore | Animation |
| --- | --- | --- |
| DISCOVER | Requête de découverte 0 saut (paquet CONTROL) : seuls les nœuds à portée directe répondent | Anneaux de sonar pendant l'écoute, éclat à la fin |
| ADVERTISE | Annonce de ce nœud (`CMD_SEND_SELF_ADVERT`) : toucher = 0 saut (valeur par défaut du protocole) ; appui long = choix « À proximité • 0 saut » ou « Tout le réseau • flood » | Ondes émises pendant l'annonce, éclat à la fin |

Au repos, les icônes « respirent » lentement : quelques images par seconde, sur
la zone de l'icône seulement. Un échec (module absent) colore le bouton en rose
sans éclat, et l'état l'explique (« Découverte impossible : vérifie le module
radio »). Dans la disposition 320 × 480, les libellés ne tiennent pas : les
boutons n'affichent plus que leur icône, le sonar pour Discover et l'antenne à
ondes pour Advertise.

Une réponse de découverte est un paquet reçu à l'instant : un nœud déjà connu
est marqué entendu avec ce SNR. Dans MeshCore, seuls les répéteurs
(`simple_repeater`) et les capteurs (`simple_sensor`) répondent ; les
compagnons et les serveurs de salon ne répondent pas. Une réponse porte le
type, le SNR et la clé publique, jamais le nom. Une annonce envoyée par l'appareil de lui-même
(`meshcore_model_set_self_advert`) ne porte pas de portée connue. Le modèle
expose les actions comme les messages : demande mise en file par
l'interface, prise par le fournisseur, résultat
(`meshcore_model_request_advert`, `meshcore_model_take_advert`,
`meshcore_model_advert_result`, et les équivalents pour la découverte). La
simulation met l'annonce à l'antenne au bout de 0,3 s. La découverte écoute
pendant 3 s ; les répéteurs et capteurs entendus y répondent un par un, puis
« Relais Moulin », un répéteur que personne n'avait entendu : il illustre
l'ajout automatique ci-dessous.

### Progression dans les boutons

Pendant une action, DISCOVER et ADVERTISE se remplissent de gauche à droite,
d'un balayage plus dense vers son bord avant, un fin liseré lumineux. Aucun
chiffre : MeshCore n'indique pas d'avancement réel. Le balayage atteint 90 % à
la durée attendue (3 s pour Discover, 1 s pour Advertise), puis monte
lentement jusqu'à 100 % à 7 s au plus. Dès que l'action se termine, il
passe à 100 % en 0,25 s, puis le bouton flashe ; un échec la fait
s'effacer en rose. DISCOVER reste toujours utilisable : en mouvement, un
appui pendant une découverte la relance (réponses oubliées, barre à zéro).

### Ajout automatique des contacts

Par défaut, CORE5 ajoute **tous** les nœuds trouvés, quel que soit leur type
(clients, répéteurs, rooms, capteurs). C'est aussi le réglage d'usine du
firmware compagnon : `manual_add_contacts = 0`. Le modèle garde ce réglage au
format MeshCore (`meshcore_autoadd_t` : `manual`, bits `autoadd_config`
0x02 client, 0x04 répéteur, 0x08 room, 0x10 capteur, 0x01 remplacer le plus
ancien quand la liste est pleine, `autoadd_max_hops`). Il le met en file pour
le fournisseur, qui l'envoie à la radio à la connexion (`CMD_SET_OTHER_PARAMS`
puis `CMD_SET_AUTOADD_CONFIG`, code 58). Options > Système > Contacts le
modifie (`meshcore_model_set_autoadd`) : TOUS (`manual = 0`), CHOISIS (types
cochés), AUCUN (`manual = 1`, aucun type), sauts au plus et remplacement du
plus ancien.

- Annonce entendue : la radio ajoute le nœud selon ce réglage ; sinon il
  reste « NON AJOUTÉ » dans la liste (`pending`).
- Réponse à Discover d'un nœud inconnu : CORE5 l'ajoute de la même façon
  (`CMD_ADD_UPDATE_CONTACT` côté radio). Il n'a pas encore de nom : la liste
  l'affiche par son type et sa clé (« Répéteur C0F07F • nom à la prochaine
  annonce ») jusqu'à son annonce.

### Partager mon contact

**MON QR**, au bout de la bande d'état, affiche le QR code de ce nœud au
format officiel `meshcore://contact/add?name=…&public_key=<64 hex>&type=1`
(docs/qr_codes.md de MeshCore), lisible par l'appli MeshCore. Le modèle garde
la clé publique complète de ce nœud (`meshcore_model_set_self_key`, lue dans
SELF_INFO).

### Scanner un QR code

**SCANNER** (icône d'appareil photo, seule en 320 × 480), à gauche de MON QR,
ouvre un viseur pour la caméra de la Tab5. Le scanner ne décode pas d'image :
le futur pilote caméra lui passe le texte lu (`meshcore_scanner_feed`), et
`meshcore_share_parse()` reconnaît les deux liens de l'appli MeshCore :

- `meshcore://contact/add?name=…&public_key=<64 hex>&type=1..4` → fiche
  CONTACT (type, nom, clé abrégée) et **AJOUTER**, ou **METTRE À JOUR** si le
  nœud est déjà un contact. Le modèle file la demande
  (`meshcore_model_request_contact`), le fournisseur l'envoie au module en
  `CMD_ADD_UPDATE_CONTACT` (chemin inconnu : routage flood jusqu'au premier
  échange) et répond par `meshcore_model_contact_result` ;
- `meshcore://channel/add?name=…&secret=<32 hex>` → fiche CANAL (public,
  #hashtag ou privé) et **REJOINDRE**, par la même voie que « Ajouter un
  canal » (`meshcore_model_request_channel`).

Le nom est décodé (`+`, `%C3%89`…), limité à 31 octets UTF-8 valides ; les
paramètres inconnus sont ignorés, le type vaut 1 par défaut. Un code étranger,
incomplet, notre propre code, un canal déjà présent ou une liste pleine sont
dits sur place et le viseur continue de chercher. Le code lu reste figé dans
le viseur, coins verts. Après confirmation, le scanner attend la radio, dit
l'échec sur place ou se ferme seul 1,1 s après le succès. Quitter l'onglet le
ferme ; une demande déjà partie suit son cours.

Sans pilote caméra, le viseur l'indique. Le simulateur présente des codes de
démo avec **F3** (un contact « Portable Delta », puis le canal #marmande) ; la
maquette, en touchant le viseur (`window.core5Scanner.feed` pour un pont
caméra).

### Toucher un nœud

Chaque ligne de la liste se touche :

| Nœud | Effet |
| --- | --- |
| Client | Messages s'ouvre sur sa conversation directe, créée si elle manque (`meshcore_model_contact_conversation`) |
| Room | Messages s'ouvre sur le salon ; s'il n'est pas connecté, la barre de saisie demande d'abord son mot de passe |
| Répéteur, capteur | sa **fiche** (on ne leur écrit pas : ils ne lisent pas de messages) |

La fiche (`meshcore_node_sheet`) reprend ce que l'on sait : type, début de la
clé, signal, dernière écoute, position et batterie annoncées. Son bouton
interroge le nœud lui-même :

- répéteur, **DEMANDER LE STATUT** (`CMD_SEND_STATUS_REQ`) : batterie, temps de
  service, paquets reçus et émis, temps d'antenne, bruit de fond ;
- capteur, **DEMANDER LES MESURES** (`CMD_SEND_TELEMETRY_REQ`, Cayenne LPP) :
  température, humidité, pression, tension, selon ce qu'il renvoie.

Demande, prise et réponse passent par le modèle
(`meshcore_model_request_status`) ; la fiche attend, dit l'absence de réponse
sur place et garde la dernière réponse. En 320 × 480 le bouton se réduit à
STATUT ou MESURES. L'ouverture se fait hors de l'événement de la ligne :
créer une conversation reconstruit la liste. Le simulateur répond en 700 ms
avec des valeurs fictives.

La console d'administration des répéteurs (connexion admin, commandes à
distance) viendra après le stockage microSD, pour garder le mot de passe
chiffré.

### Raccourci de l'accueil

La ligne « DERNIÈRE ANNONCE » du panneau RÉSEAU porte un bouton **ANNONCER**,
qui envoie une annonce 0 saut. La valeur suit l'action : « en cours… »,
« échec », puis l'âge court et la portée (« < 1 min · 0 saut », « 12 min ·
flood »). En 320 × 480, le bouton ne garde que l'icône d'antenne et la valeur
que l'âge.

## Identité et panneau RÉSEAU

En haut à droite de chaque page, « SECURE DATA LINK » laisse place au nom du
nœud local suivi de « MESHCORE » (« MESHCORE » seul si le nom est inconnu).

Le panneau en bas à droite de l'Accueil s'appelle « RÉSEAU » et affiche :

| Ligne | Contenu |
| --- | --- |
| Nœuds entendus · 1 h | Nombre de nœuds entendus dans l'heure, dont les répéteurs |
| Dernier signal | RSSI, SNR et âge du dernier paquet reçu, par heure de réception |
| Messages non lus | Messages non lus de toutes les conversations |
| Dernière annonce | Âge de la dernière annonce envoyée par ce nœud, ou « jamais » |

Sans heure fournie par le fournisseur, chaque ligne affiche « — ». L'étiquette
« SIMULATION » n'apparaît que lorsque les données sont simulées. Le modèle
reçoit l'heure du fournisseur (notification toutes les 10 s), le compteur de
messages non lus et la date de la dernière annonce locale ; la simulation
annonce le nœud toutes les 15 minutes tant que la liaison est établie.

### Nom du nœud (Options)

Options > Système s'ouvre sur **Profil Mesh** : le nom actuel et **MODIFIER**
(crayon seul en 320 × 480). La feuille « NOM DU NŒUD » propose le nom actuel
au clavier CORE5 ; le champ refuse au-delà de 31 octets UTF-8, comme le module
(`node_name` de MeshCore). **ENREGISTRER** retire les espaces autour, refuse un
nom vide ou inchangé, puis file la demande dans le modèle
(`meshcore_model_request_name`). Le fournisseur l'envoie en
`CMD_SET_ADVERT_NAME` et répond par `meshcore_model_name_result` : le nom du
modèle ne change qu'après la confirmation du module, et l'identité en haut à
droite, MON QR et la feuille suivent. La feuille attend la radio, dit l'échec
sur place (sans module), se ferme sur un succès.

Les autres nœuds ne voient le nouveau nom qu'à la prochaine annonce : la ligne
le dit et offre **ANNONCER** (annonce 0 saut) jusqu'à ce qu'elle parte.
Quitter l'onglet ferme la feuille. Le simulateur enregistre le nom en 250 ms.

### Radio LoRa et contacts inactifs (Options > Système)

**Radio LoRa (MeshCore)** affiche fréquence, bande, SF, CR et puissance du
module. **MODIFIER** ouvre l'éditeur : fréquence au clavier CORE5 (virgule ou
point), préréglage **EU/UK ÉTROIT** (869,618 MHz, 62,5 kHz, SF8, CR 4/8),
bandes 31,25 à 500 kHz, SF 5 à 12, CR 4/5 à 4/8, puissance −9 à 22 dBm.
**APPLIQUER** vérifie (`meshcore_model_radio_valid`, 150 à 960 MHz) puis
demande **CONFIRMER** pendant 4 s : un réglage différent des autres nœuds
coupe la liaison. Le modèle met la demande en file
(`meshcore_model_request_radio`) ; le fournisseur envoie
`CMD_SET_RADIO_PARAMS` (11) puis `CMD_SET_RADIO_TX_POWER` (12) et répond par
`meshcore_model_radio_result`. L'éditeur attend la réponse, se ferme sur un
succès, dit l'échec sur place. Le simulateur applique en 400 ms.

**Supprimer les contacts inactifs depuis** 7, 30 ou 90 jours : seuls les
contacts de la radio (pas « NON AJOUTÉ »), pas entendus depuis ce délai et
**sans conversation** (message direct ou salon). Le nombre s'affiche avant ;
**SUPPRIMER** puis **CONFIRMER** (4 s) met les clés en file
(`meshcore_model_request_purge`) ; le fournisseur envoie un
`CMD_REMOVE_CONTACT` par clé et répond par `meshcore_model_purge_result`
(simulateur : 500 ms).

## Carte

La page Carte est une page « toile de fond » (`meshcore_workspace_set_backdrop`) :
le corps de la page passe derrière le titre, l'identité et l'état du module, et
les trois encadrés disparaissent. La carte (`src/ui/meshcore_map.c`) y dessine
les tuiles du fond choisi, un quadrillage de latitude et longitude, le
réticule, l'échelle, l'indicateur (hors ligne, cache, en ligne, hors ligne
strict) et les coordonnées, puis fond ses bords dans la page.

Couche application, sans LVGL :
- `meshcore_basemap` : fonds intégrés (Geoapify, CARTO) et leurs conditions,
  `layer.json`, inventaire de la microSD ;
- `meshcore_tiles` : fil de lecture, 32 emplacements, ordre permanent → cache
  → téléchargement → zoom inférieur → graticule ;
- `meshcore_png` : décodeur PNG sans allocation ;
- `meshcore_tile_cache` et `meshcore_clock` : cache temporaire, expiration
  fiable après redémarrage ;
- `meshcore_tile_job` : zones, reprise, quota ;
- `meshcore_storage` : écritures atomiques, présence de la carte ;
- `meshcore_map_config` : réglages ;
- `meshcore_http`, `meshcore_tile_fetch` : requêtes CARTO et Geoapify,
  téléchargeur (2 requêtes, annulation, pauses, quota, cache, zones) ;
  transports OpenSSL (simulateur) et esp_http_client (Tab5) ;
- `meshcore_wifi`, `meshcore_net_probe` : gestionnaire Wi-Fi et accès
  Internet ; `src/ui/meshcore_connectivity.c` relie le Wi-Fi à la carte et
  à la barre d'état (`meshcore_model_set_wifi`) ;
- `meshcore_keys` : clés API CARTO et Geoapify, états (absente, renseignée,
  vérification, valide, invalide, quota, indisponible ; réponses de test
  marquées « test simulé »), stockage en mémoire vive (simulateur) ou NVS
  chiffrée (`src/platform/esp32/meshcore_keys_nvs.c`, Tab5).

Options > Carte (`src/ui/meshcore_map_settings.c`) passe par
`meshcore_map_set_config()`. La projection et la position par défaut sont dans
`src/app/meshcore_geo.c`. Détails, fournisseurs, formats et préparation sur
PC : `docs/MAPS.md`.

## Indicateur du module radio

Sur chaque page, l'ancien indicateur `SCAN ACTIVE` montre l'état de la liaison
avec le module radio branché sur le Tab5 (M5Stack Unit C6L, SX1262 + ESP32-C6) :

| État du modèle | Libellé | Animation |
| --- | --- | --- |
| Déconnecté | AUCUN MODULE | Aucune, point gris (rien n'est redessiné) |
| Connexion | CONNEXION EN COURS… | Arc tournant (1 s par tour), point qui respire |
| Connecté | MODULE CONNECTÉ | Annonce de 1,2 s (anneau qui s'élargit), puis les deux ondes permanentes de la V3 |
| Erreur | ERREUR MODULE | Aucune, point rouge |

L'annonce ne se rejoue pas en changeant de page : elle part du moment où la
liaison s'établit. La navigation est seule abonnée au modèle et relaie l'état
aux cinq pages et à la barre d'état.

Seuils provisoires de fraîcheur : **récent** sous 30 minutes, **inactif**
jusqu'à 24 heures, **périmé** au-delà. Ils sont à valider avec l'écran Contacts.

## Scénarios de simulation

Même scénario, même graine et même séquence d'appels donnent exactement le même
état, quel que soit le découpage du temps (vérifié par empreinte du modèle).
Toutes les données sont marquées simulées.

| Scénario | Contenu |
| --- | --- |
| A — Réseau normal | Liaison établie, préréglage EU/UK Narrow (869,618 MHz, 62,5 kHz, SF8, CR 4/8, 14 dBm), 6 nœuds d'âges variés dont un périmé, annonces toutes les 20 à 60 s, messages reçus toutes les 45 à 120 s |
| B — Réseau vide | Liaison établie, configuration radio connue, aucun nœud ni message |
| C — Réseau chargé | Table pleine (32 nœuds), 48 identités possibles, annonces toutes les 2 à 6 s : les remplacements sont exercés |
| D — Dégradation radio | RSSI de −125 à −115 dBm, SNR de −15 à −5 dB ; 30 % des messages sont des envois qui expirent faute d'accusé |
| E — Perte de connexion | Liaison perdue à 10 s, puis plus aucune donnée ; les nœuds vieillissent |
| F — Transmission en échec | Un message envoyé toutes les 30 s, expiré 10 s plus tard faute d'accusé |
| G — Données incomplètes | Pas de configuration radio ni de nom local ; noms vides, types inconnus, aucune position ni batterie, signal parfois absent |
| H — Reconnexion | Départ déconnecté avec des données anciennes ; connexion en cours à 3 s, établie à 8 s, puis chaque nœud est réentendu toutes les 500 ms |

Contrôles : `meshcore_sim_start()`, `meshcore_sim_reset()`,
`meshcore_sim_set_paused()`, `meshcore_sim_advance()` et `meshcore_sim_inject()`
(annonce, message, échec d'envoi, perte ou retour de liaison). Une injection
fonctionne aussi en pause ; une annonce ou un message ne peut pas être injecté
sans liaison établie.

Les noms, identifiants et coordonnées sont fictifs. Les clés sont des préfixes
de 6 octets dérivés de la graine, sans rapport avec de vraies clés MeshCore.

## Limites connues

- Les messages sont simulés : aucun lien radio réel ne les transmet encore.
  Les chemins de routage ne sont pas modélisés (seul le nombre de sauts d'un
  message reçu l'est).
- 10 conversations de 20 messages : à redimensionner selon la mémoire réelle du
  Tab5 (PSRAM) quand le lien radio existera.
- Les glyphes hors du jeu de caractères des polices (émojis, autres alphabets)
  ne s'affichent pas dans les bulles.
- La limite de 32 nœuds convient à l'Accueil ; l'écran Contacts pourra demander
  davantage, à dimensionner selon la mémoire réelle du Tab5.
- Le fournisseur réel (MeshCore sur le Tab5 ou firmware compagnon sur un module
  radio externe) reste à choisir.

## Vérification

```bash
cmake --build build --target test_meshcore_model
ctest --test-dir build -R meshcore_model --output-on-failure
```
