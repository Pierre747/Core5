<p align="center">
  <picture>
    <source media="(prefers-color-scheme: light)" srcset="docs/readme/hero-fr-light.svg">
    <img src="docs/readme/hero-fr-dark.svg" alt="CORE5, terminal MeshCore pour la M5Stack Tab5" width="900">
  </picture>
</p>

<p align="center">
  <a href="https://github.com/Pierre747/Core5/releases"><img alt="Version" src="https://img.shields.io/badge/version-0.9.25%20b%C3%AAta-a855f7?style=for-the-badge"></a>
  <img alt="MeshCore" src="https://img.shields.io/badge/MeshCore-1.19-c49bff?style=for-the-badge">
  <a href="LICENSE"><img alt="Licence MIT" src="https://img.shields.io/badge/licence-MIT-e0457b?style=for-the-badge"></a>
</p>

<p align="center"><a href="README.md">English</a> · <b>Français</b></p>

**CORE5 fait d'une M5Stack Tab5 une messagerie hors réseau.** Branche-lui ta
radio MeshCore (un compagnon RAK, Heltec, LilyGO ou Seeed en USB, ou un
M5Stack Unit C6L), et tu parles à tout le maillage MeshCore depuis un écran
tactile de 5 pouces : sans téléphone, sans Internet, sans application.

- 💬 **Parler** : canaux, messages directs avec accusés de réception, rooms.
- 🗺️ **Voir** : les nœuds autour de toi sur une carte et un radar, un trace-route saut par saut.
- 🔋 **Vivre avec** : historique gardé, Wi-Fi, GPS, code PIN, en français, anglais ou espagnol.

> [!IMPORTANT]
> **Ta radio : un compagnon MeshCore sur le port USB-A, ou un Unit C6L sur le
> port Grove.** Tout compagnon MeshCore en **firmware compagnon USB** va sur le
> port USB-A de la Tab5 (**obligatoirement l'USB-A**, jamais l'USB-C) : les cartes à USB natif (nRF52840, ESP32-S3… ;
> vérifié avec la Heltec Mesh Node T096) et, depuis la 0.9.35, les cartes à
> puce USB-série (CP210x, CH340/CH9102, FTDI ; en essai). Pas besoin de Unit
> C6L. Depuis la 0.9.36, les compagnons **Bluetooth** aussi (en essai) :
> RECHERCHER, puis le PIN. La Tab5 dit quand ce qui est branché ne peut pas
> marcher.

<p align="center">
  <img src="docs/readme/tour-fr.gif" alt="CORE5 qui démarre, puis l'Accueil, les Messages, les Contacts et les Options" width="800">
</p>

## ⚡ Démarrer en 3 étapes

| | |
|:---:|---|
| **1** | **Prépare ta radio.** Un compagnon MeshCore : flashe-le en firmware **compagnon USB** ([flasheur MeshCore](https://flasher.meshcore.io)), branche-le sur le port USB-A de la Tab5. Ou un Unit C6L : son [flasheur web](https://pierre747.github.io/meshcore-m5stack-unit-c6l/), mode **Grove**, port Grove de la Tab5. |
| **2** | **Installe CORE5 en un clic** avec [M5Burner](https://burner.m5stack.com/KJ5AVE) (Windows, macOS, Linux) : branche la Tab5 en USB, ouvre CORE5, touche **Burn**. |
| **3** | **C'est fini !** Chaque mise à jour arrive ensuite **par le Wi-Fi**, depuis la Tab5 : Options › Mise à jour › **INSTALLER**. Tes réglages restent. M5Burner ne sert qu'à la première installation : il efface toute la mémoire. |

<p align="center">
  <a href="https://burner.m5stack.com/KJ5AVE"><img src="docs/readme/button-burner-fr.svg" alt="Installer CORE5 avec M5Burner" width="440"></a>
  <a href="https://github.com/Pierre747/Core5/releases"><img src="docs/readme/button-download-fr.svg" alt="Télécharger CORE5" width="440"></a>
</p>

> [!TIP]
> Tu préfères un terminal ? La [documentation](DOCUMENTATION.fr.md#installer-et-mettre-à-jour)
> donne les commandes pour Windows, macOS et Linux, avec d'abord une copie du
> firmware d'usine. Rien ne touche aux eFuses de la Tab5 : tu peux toujours
> revenir en arrière.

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
| **2** | Touche **CONNECTER**, refais ce qui ne va pas sur la Tab5, puis **ARRÊTER**. Pour ajouter les journaux de la microSD : Options › Diagnostic › **GÉNÉRER LES JOURNAUX**, puis **ENVOYER PAR USB** pendant l'enregistrement. |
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

## ❤️ Crédits

- 📡 [MeshCore](https://github.com/meshcore-dev/MeshCore), le maillage LoRa ouvert avec lequel CORE5 dialogue.
- 🎨 [LVGL](https://lvgl.io) pour l'interface, [ESP-IDF](https://github.com/espressif/esp-idf) pour la Tab5.
- 📄 CORE5 : [licence MIT](LICENSE) ; les polices et les autres composants gardent la leur ([détails](THIRD_PARTY_NOTICES.md)).

<sub>Projet communautaire indépendant, non affilié à MeshCore, M5Stack ni Espressif.</sub>
