# MeshCore T5 — règles permanentes

## Communication

Communiquer en français et tutoyer l’interlocuteur avec chaleur et simplicité. Le surnom de l’assistant est Sam.

## Architecture et méthode

- Inspecter le code existant avant toute modification et respecter les conventions du dépôt.
- Le simulateur utilise C99, CMake, SDL2 et LVGL 10.0.0-dev (version à vérifier dans `lvgl/include/lvgl/lv_version.h`). Utiliser les API de la version réellement présente.
- Placer les modules graphiques dans `src/ui/`, séparés en `.c` et `.h`, et les tests du projet dans `tests/`.
- Centraliser les choix de polices dans `src/ui/meshcore_typography.c`. Conserver les textes en UTF-8 NFC et les glyphes français. Régénérer `src/ui/fonts/` avec `tools/fonts/generate.py` plutôt que modifier ces ressources à la main ; conserver les TTF, licences et instructions dans `assets/fonts/`.
- Toute zone défilante reçoit la barre de défilement CORE5 (dégradé violet, rail sombre), sans exception : appeler `meshcore_ui_scroller()` dans le firmware ; dans la maquette HTML, les règles `::-webkit-scrollbar` globales s'en chargent, ne pas les surcharger.
- Créer directement les fichiers au bon emplacement et adapter CMake lorsque nécessaire.
- Préserver les configurations de compilation et de débogage fonctionnelles : `build/`, `bin/main`, `simulator.code-workspace` et F5. La résolution logique native est 1280 × 720 paysage ; le zoom CMake `MESHCORE_SIMULATOR_ZOOM` change uniquement la taille de fenêtre. Conserver les tests de compatibilité UI à 320 × 480.
- Réaliser des changements progressifs et faciles à vérifier, sans dépendances superflues.
- Confronter toute proposition aux garde-fous matériels de la Tab5 (`docs/CONTRAINTES_TAB5.md`) : rendu logiciel, RAM interne rare, débit PSRAM partagé avec l'écran, lisibilité à 294 ppp.
- Ne jamais modifier inutilement les fichiers tiers de LVGL ou FreeRTOS.

## Gestion mémoire et sécurité

- Privilégier les allocations statiques ou les objets gérés par LVGL lorsqu’ils conviennent. Éviter toute allocation dynamique inutile.
- Vérifier systématiquement allocations, pointeurs et limites des tableaux.
- Prévenir fuites mémoire, doubles libérations, accès hors limites, pointeurs pendants et comportements indéfinis.
- Respecter le cycle de vie des objets LVGL, des callbacks et de leurs données associées. Ne pas conserver de pointeurs vers des objets détruits.
- Valider les entrées externes, notamment les futurs messages radio.
- Ne jamais ignorer silencieusement les erreurs importantes.
- Privilégier un code C simple, lisible, modulaire et maintenable.

## Tests et qualité — pour chaque modification de code

1. Examiner les risques de régression et de sécurité mémoire.
2. Ajouter ou adapter des tests automatisés pertinents et prévoir des tests de non-régression.
3. Compiler et vérifier les éventuels nouveaux avertissements.
4. Exécuter les tests disponibles (`ctest --test-dir build --output-on-failure`).
5. Utiliser AddressSanitizer et UndefinedBehaviorSanitizer pour les constructions natives de test lorsque l’environnement le permet, sans les imposer au firmware embarqué. Utiliser un répertoire distinct sous `build/` pour préserver F5.
6. Ne jamais annoncer qu’un test a réussi sans l’avoir réellement exécuté.
7. Signaler explicitement les vérifications impossibles, les limites des outils mémoire et les risques résiduels.
8. Présenter un bilan des fichiers modifiés, des tests exécutés et des résultats.
