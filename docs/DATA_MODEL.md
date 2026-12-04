# Modèle de données et simulation déterministe

Étape B1 de l'audit UX/UI de l'Accueil. Ce module fournit l'état applicatif
que l'interface consommera, et un fournisseur de simulation reproductible.
La barre d'état, l'indicateur du module, l'identité, les cartes radio et le
panneau RÉSEAU sont branchés sur le modèle ; le radar affiche encore ses
nœuds de démonstration. Aucune donnée radio réelle n'est lue.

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

## Cartes radio de l'Accueil

Les quatre cartes de l'Accueil affichent la configuration radio du modèle :
fréquence (MHz, au kHz près), spreading factor, coding rate et bande passante
(kHz, sans zéros inutiles : 62.5, 125, 31.25). Une configuration absente ou
invalide s'affiche « — ». L'écran Options écrira cette configuration ; en
attendant, la simulation fournit le préréglage EU/UK Narrow
(869.618 MHz, SF8, 4/8, 62.5 kHz).

## Encadrés de la page Messages

| Encadré | Contenu |
| --- | --- |
| CHANNELS | Nombre de canaux configurés, canal public compris |
| DM | Messages directs non lus (seuls les messages directs sont modélisés pour l'instant) |
| ROOMS | Nombre de salons (room servers) connus |

Le chiffre est centré dans l'encadré, et « non lus » est centré sur la hauteur
des chiffres. Valeur inconnue : « — », sans unité. La simulation déclare deux canaux (sauf
le scénario G).

## Identité et panneau RÉSEAU

En haut à droite de chaque page, « SECURE DATA LINK » laisse place au nom du
nœud local suivi de « MESHCORE » (« MESHCORE » seul si le nom est inconnu).

Le panneau en bas à droite de l'Accueil s'appelle « RÉSEAU » et affiche :

| Ligne | Contenu |
| --- | --- |
| Nœuds entendus · 1 h | Nombre de nœuds entendus dans l'heure, dont les répéteurs |
| Dernier signal | RSSI, SNR et âge du dernier paquet reçu, par heure de réception |
| Messages non lus | Compteur des messages reçus, remis à zéro par l'écran Messages (à venir) |
| Dernière annonce | Âge de la dernière annonce envoyée par ce nœud, ou « jamais » |

Sans heure fournie par le fournisseur, chaque ligne affiche « — ». L'étiquette
« SIMULATION » n'apparaît que lorsque les données sont simulées. Le modèle
reçoit l'heure du fournisseur (notification toutes les 10 s), le compteur de
messages non lus et la date de la dernière annonce locale ; la simulation
annonce le nœud toutes les 15 minutes tant que la liaison est établie.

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

- Le contenu des messages n'est pas encore modélisé : seuls les événements le
  sont. L'écran Messages demandera sa propre structure.
- Les accusés de réception et les chemins de routage ne sont pas modélisés.
- La limite de 32 nœuds convient à l'Accueil ; l'écran Contacts pourra demander
  davantage, à dimensionner selon la mémoire réelle du Tab5.
- Le fournisseur réel (MeshCore sur le Tab5 ou firmware compagnon sur un module
  radio externe) reste à choisir.

## Vérification

```bash
cmake --build build --target test_meshcore_model
ctest --test-dir build -R meshcore_model --output-on-failure
```
