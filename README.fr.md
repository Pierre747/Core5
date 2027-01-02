<p align="center">
  <picture>
    <source media="(prefers-color-scheme: light)" srcset="docs/readme/hero-fr-light.svg">
    <img src="docs/readme/hero-fr-dark.svg" alt="CORE5, terminal MeshCore pour la M5Stack Tab5" width="900">
  </picture>
</p>

<p align="center">
  <a href="https://github.com/Pierre747/Core5/releases/latest"><img alt="Version" src="https://img.shields.io/badge/version-1.3.0%20stable-a855f7?style=for-the-badge"></a>
  <img alt="MeshCore" src="https://img.shields.io/badge/MeshCore-1.19-c49bff?style=for-the-badge">
  <img alt="Radio" src="https://img.shields.io/badge/radio-USB%20%C2%B7%20Bluetooth%20%C2%B7%20C6L-7e22ce?style=for-the-badge">
  <a href="LICENSE"><img alt="Licence MIT" src="https://img.shields.io/badge/licence-MIT-e0457b?style=for-the-badge"></a>
</p>

<p align="center"><a href="README.md">English</a> · <b>Français</b></p>

**CORE5 fait d'une M5Stack Tab5 une messagerie hors réseau.** Associe-lui
**n'importe quel compagnon MeshCore**, et tu parles à tout le maillage depuis un
écran tactile de 5 pouces : sans téléphone, sans Internet, sans application.

<p align="center">
  <img src="docs/images/fr/tour.webp" alt="CORE5 qui démarre, puis l'accueil, la radio, les messages, les contacts, la carte et les options" width="860">
</p>

> [!IMPORTANT]
> **CORE5 est ouvert à tous les compagnons MeshCore.** Il n'est plus réservé au
> Unit C6L : un compagnon RAK, Heltec, LilyGO, Seeed… marche tel quel, branché en
> USB ou associé en Bluetooth.

## 📡 Ta radio, comme tu veux

| 🔌 **USB** | 📶 **Bluetooth** | 🧩 **Unit C6L** |
|:---|:---|:---|
| Un compagnon en **firmware USB**, sur le port **USB-A** de la Tab5 (qui l'alimente). | Un compagnon en **firmware Bluetooth** : RECHERCHER, puis son **PIN**. La Tab5 s'y reconnecte seule ensuite. | Le module LoRa de M5Stack, sur le port **Grove**, en mode Grove. |
| Vérifié avec la Heltec Mesh Node T096 et la Seeed Xiao ESP32-S3 + Wio-SX1262. | Jusqu'à quatre compagnons associés, un appui pour passer de l'un à l'autre. | [Son flasheur web](https://pierre747.github.io/meshcore-m5stack-unit-c6l/) en un clic. |

En **AUTOMATIQUE** (le réglage par défaut), CORE5 prend l'USB, puis le compagnon
Bluetooth associé, puis le port Grove. Il ne parle à ta radio que par les
commandes officielles du protocole compagnon MeshCore : il reste compatible
avec tous les appareils et toutes les applications MeshCore.

## ✨ Ce que fait CORE5

<table>
  <tr>
    <td width="50%"><img src="docs/images/fr/bluetooth.webp" alt="Association d'un compagnon Bluetooth avec son PIN"><br><b>Bluetooth en un geste</b> : la pastille RADIO de l'accueil ouvre la fenêtre radio. On cherche, on touche son compagnon, on tape son PIN.</td>
    <td width="50%"><img src="docs/images/fr/route.webp" alt="La route d'un contact dessinée sur la carte"><br><b>Le chemin sur la carte</b> : la route d'un contact, ou celle d'un message relayé, de répéteur en répéteur.</td>
  </tr>
  <tr>
    <td><img src="docs/images/fr/setup.webp" alt="L'assistant d'accueil, écran par écran"><br><b>Assistant d'accueil</b> : langue et horloge, radio, Wi-Fi, ton nœud, code PIN, puis un récapitulatif.</td>
    <td><img src="docs/images/fr/trace.webp" alt="Un trace-route saut par saut"><br><b>Trace-route</b> : la route aller-retour vers un nœud, avec le signal à chaque saut.</td>
  </tr>
  <tr>
    <td><img src="docs/images/fr/discover.webp" alt="DISCOVER : les nœuds à portée répondent"><br><b>DISCOVER et ADVERTISE</b> : les nœuds à portée directe répondent, toi tu t'annonces.</td>
    <td><img src="docs/images/fr/banner.webp" alt="Un bandeau de nouveau message qui glisse depuis le haut"><br><b>Bandeaux</b> : nouveau message, radio perdue ou revenue, nouvelle version ; un appui y emmène.</td>
  </tr>
  <tr>
    <td><img src="docs/images/fr/info.webp" alt="Les infos d'un message : répéteurs traversés, signal"><br><b>Infos d'un message</b> : appui long, et on voit par quels répéteurs il est passé, avec le signal.</td>
    <td><img src="docs/images/fr/quick-replies.webp" alt="Les réponses rapides à côté du champ"><br><b>Réponses rapides</b> : 10 phrases prêtes à l'emploi, à un appui du champ de message.</td>
  </tr>
  <tr>
    <td><img src="docs/images/fr/admin-console.webp" alt="La console d'administration d'un répéteur"><br><b>Administrer tes répéteurs</b> : à distance, avec leur mot de passe retenu et chiffré ; voisins, horloge, puissance, redémarrage, et une console pour toute commande.</td>
    <td><img src="docs/images/fr/pointing.webp" alt="Le pointage d'antenne vers un répéteur"><br><b>Pointer ton antenne</b> : le SNR dans les deux sens toutes les 3 à 5 s, le meilleur, et un bip plus aigu quand la liaison s'améliore.</td>
  </tr>
  <tr>
    <td><img src="docs/images/fr/position-share.webp" alt="La touche 📍 et une position reçue"><br><b>Partager ta position</b> : la touche 📍 l'ajoute au message (GPS, position fixe ou point touché sur la carte).</td>
    <td><img src="docs/images/fr/position-map.webp" alt="Une position reçue sur la carte"><br><b>Sur la carte</b> : une position reçue, de CORE5 ou d'une autre appli MeshCore, s'ouvre sur la carte avec la distance.</td>
  </tr>
</table>

- 💬 **Parler** : canaux (Public, #hashtag, privés par QR code), messages directs avec accusés de réception, rooms, réponses rapides.
- 🏷️ **Nommer** : renomme un contact ou un répéteur à ta façon, sur ta Tab5 seulement ; son nom annoncé reste visible en petit.
- 🗺️ **Voir** : la carte (OpenStreetMap sans clé, CARTO et Geoapify avec [ta clé gratuite](DOCUMENTATION.fr.md#obtenir-une-clé-de-carte-facultatif), tes tuiles sur la microSD), les nœuds autour de toi, le GPS.
- 🛠️ **Administrer** : tes répéteurs à distance, avec leur mot de passe retenu et chiffré, et une console ; pointe ton antenne au bip.
- 🔐 **Garder** : historique chiffré, code PIN, effacement d'urgence, aucune clé ni mot de passe dans les journaux.
- 🌍 **Vivre avec** : anglais, français, espagnol, allemand, chinois ; les lettres de toute l'Europe, avec les accents par appui long au clavier ; 1 400 émojis et les drapeaux ; Wi-Fi ; animations légères ; mises à jour signées par le Wi-Fi.
- 💾 **Avec ou sans microSD** : sans carte, tout est gardé dans la mémoire de la Tab5, avec une petite carte hors ligne ; seules les cartes téléchargées d'avance demandent une microSD.

## ⚡ Démarrer en 3 étapes

| | |
|:---:|---|
| **1** | **Prépare ta radio.** Un compagnon MeshCore : flashe-le avec le [flasheur MeshCore](https://flasher.meshcore.io) en firmware **USB** (et branche-le sur le port USB-A de la Tab5) ou **Bluetooth**. Ou un Unit C6L : son [flasheur web](https://pierre747.github.io/meshcore-m5stack-unit-c6l/), mode **Grove**, port Grove de la Tab5. |
| **2** | **Installe CORE5 en un clic** avec [M5Burner](https://burner.m5stack.com/JJ82DR) (Windows, macOS, Linux) : branche la Tab5 en USB-C, ouvre CORE5, touche **Burn**. L'assistant d'accueil s'ouvre. |
| **3** | **C'est fini !** Chaque mise à jour arrive ensuite **par le Wi-Fi**, depuis la Tab5 : Options › Mise à jour et à propos › **INSTALLER**. Tes réglages restent. M5Burner ne sert qu'à la première installation : il efface toute la mémoire. |

<p align="center">
  <a href="https://burner.m5stack.com/JJ82DR"><img src="docs/readme/button-burner-fr.svg" alt="Installer CORE5 avec M5Burner" width="440"></a>
  <a href="https://github.com/Pierre747/Core5/releases/latest"><img src="docs/readme/button-download-fr.svg" alt="Télécharger CORE5" width="440"></a>
</p>

> [!TIP]
> Tu préfères un terminal ? La [documentation](DOCUMENTATION.fr.md#installer-et-mettre-à-jour)
> donne les commandes pour Windows, macOS et Linux, avec d'abord une copie du
> firmware d'usine. Rien ne touche aux eFuses de la Tab5 : tu peux toujours
> revenir en arrière.

## 🧰 Le matériel essayé avec CORE5

<table>
  <tr>
    <td align="center" width="33%"><img src="docs/images/hardware/unit-c6l.webp" alt="M5Stack Unit C6L" width="200"><br><b>M5Stack Unit C6L</b><br><sub>Radio LoRa (SX1262 + ESP32-C6), 868 / 922 MHz, port Grove</sub></td>
    <td align="center" width="33%"><img src="docs/images/hardware/gps-v2.webp" alt="Module GPS M5Stack V2" width="200"><br><b>M5Stack GPS V2</b><br><sub>ATGM336H-6N sur le M5-Bus, interrupteurs <b>2 et 7</b> sur ON</sub></td>
    <td align="center" width="33%"><img src="docs/images/hardware/gnss-antenna.webp" alt="Antenne GNSS spirale BT-104D" width="200"><br><b>Antenne GNSS BT-104D (en option)</b><br><sub>Spirale active GPS, GLONASS, BeiDou, Galileo (SMA), pour un usage nomade, à la place de l'antenne à câble d'un mètre livrée avec le module ; <b>inutilisable sans un adaptateur droit SMA mâle vers SMA femelle</b>, pour que le boîtier se referme</sub></td>
  </tr>
</table>

Le détail (branchements, interrupteurs, réglages) est dans la [documentation](DOCUMENTATION.fr.md#le-matériel-essayé-avec-core5).

## 📚 Envie de tous les détails ?

Chaque écran, les Options, tes données, le dépannage et la compilation : tout
est dans la documentation, en français et en anglais, avec un thème clair et
un thème sombre.

<p align="center">
  <a href="https://pierre747.github.io/Core5/documentation/fr/"><img src="docs/readme/button-docs-fr.svg" alt="Lire la documentation" width="440"></a>
</p>

<p align="center"><sub>Aussi lisible <a href="DOCUMENTATION.fr.md">sur GitHub</a> · Les nouveautés : <a href="CHANGELOG.fr.md">journal des versions</a></sub></p>

## 🐞 Un souci ? Signale-le en 2 minutes

Pas besoin de savoir ce qu'est un journal série : la **page de signalement**
le lit dans ton navigateur et ne garde que ce qui aide à corriger.

| | |
|:---:|---|
| **1** | Branche la Tab5 à un ordinateur avec un câble USB-C et ouvre la [page de signalement](https://pierre747.github.io/Core5/report/) dans **Chrome, Edge ou Opera**. |
| **2** | Touche **CONNECTER**, refais ce qui ne va pas sur la Tab5, puis **ARRÊTER**. Pour ajouter les journaux de la Tab5 : Options › Diagnostic › **GÉNÉRER LES JOURNAUX**, puis **ENVOYER PAR USB** pendant l'enregistrement. |
| **3** | Relis le rapport, puis **TÉLÉCHARGE-LE** ou **OUVRE UN TICKET GITHUB** avec. |

<p align="center">
  <a href="https://pierre747.github.io/Core5/report/"><img src="docs/readme/button-report-fr.svg" alt="Signaler un problème" width="440"></a>
</p>

> [!NOTE]
> **Privé par conception.** Le rapport garde la version, les avertissements,
> les erreurs et un éventuel rapport de plantage, rien d'autre. Les noms de
> réseaux et de nœuds, les adresses IP et MAC, les clés et les mots de passe
> sont masqués, et rien ne quitte ton navigateur tant que tu ne l'envoies pas
> toi-même. [Comment ça marche](DOCUMENTATION.fr.md#signaler-un-problème).

## 🙏 Remerciements

<table>
  <tr>
    <td align="center" width="140">
      <a href="https://github.com/ArtGateOne"><img src="https://github.com/ArtGateOne.png?size=200" width="88" alt="ArtGateOne" style="border-radius:50%"><br><b>ArtGateOne</b></a>
    </td>
    <td>
      <b>Premier testeur de CORE5.</b> Presque chaque version essayée sur sa Tab5 (écran ST7123, compagnon USB), des dizaines de journaux détaillés, et les issues
      <a href="https://github.com/Pierre747/Core5/issues/2">#2</a> à <a href="https://github.com/Pierre747/Core5/issues/9">#9</a> :
      le port USB-A, le GPS, les polices, la mémoire interne, les réponses, le fuseau horaire, la vision nocturne et l’alimentation. Beaucoup de correctifs de la 1.0 et de la 1.1 viennent de ses rapports. Merci !
    </td>
  </tr>
</table>

## ❤️ Crédits

- 📡 [MeshCore](https://github.com/meshcore-dev/MeshCore), le maillage LoRa ouvert avec lequel CORE5 dialogue.
- 🎨 [LVGL](https://lvgl.io) pour l'interface, [ESP-IDF](https://github.com/espressif/esp-idf) pour la Tab5.
- 📄 CORE5 : [licence MIT](LICENSE) ; les polices et les autres composants gardent la leur ([détails](THIRD_PARTY_NOTICES.md)).

<sub>Les images de l'interface sont dessinées par le code même de CORE5, avec un maillage inventé. Projet communautaire indépendant, non affilié à MeshCore, M5Stack ni Espressif.</sub>
