# Préparation de la première publication — Mission 5

## Validation pour la mission 6

Le propriétaire a validé la publication du code original sous MIT avec le
copyright **2026 MeshCore T5 contributors**, la conservation de l’historique
existant et la destination **https://github.com/Pierre747/Core5**, branche
**main**. L’identité du nouveau commit utilise le compte GitHub du propriétaire
et son adresse `noreply`, sans publier d’adresse personnelle.

Les sections ci-dessous conservent le rapport de préparation de la mission 5.
Les mentions de décisions alors en attente et d’anciens remotes sont historiques.
L’état effectif de la publication et du dépôt se vérifie dans Git/GitHub.

La notice OFL originale de Rajdhani contient un espace final. Une règle ciblée
dans `.gitattributes` préserve ses octets et exclut uniquement cette notice du
contrôle d’espaces en fin de ligne ; les autres contrôles restent actifs.

## Rapport historique de préparation

État vérifié localement le **11 novembre 2026**. Nom prévu du futur dépôt :
`MeshCore-T5`. **Aucun commit, push, dépôt distant, publication ou réécriture
d’historique n’est effectué pendant cette préparation.**

## Présentation publique et conservation de la documentation

Le [README](../../README.md) comporte une section française, puis une section
anglaise, avec navigation par ancres. Il présente le prototype graphique,
le Tab5 et le module C6L comme cibles futures, les fonctions effectivement
disponibles, les limites, la compilation native et F5. Il distingue clairement
le simulateur d’un firmware MeshCore fonctionnel. Aucune capture n’est ajoutée.

Le README précédent est conservé dans
[DEVELOPMENT_HISTORY.md](DEVELOPMENT_HISTORY.md), avec correction des liens
relatifs et conservation de l’illustration amont sous forme de lien simple.
Ses résultats sont historiques. La validation visuelle des polices et de la
navigation avec F5 a été confirmée par le porteur du projet ; elle n’a pas été
réexécutée manuellement pendant cette mission.
Le [guide des polices](../../assets/fonts/README.md) reste inchangé.

## Licence

[LICENSE](../../LICENSE) reprend le texte MIT, avec l’année **2026** et
l’attribution collective **MeshCore T5 contributors**. Cette formulation ne
prétend pas créer une organisation ou identifier une personne. **Le libellé
du titulaire reste à confirmer avant publication** ; aucune identité personnelle
n’a été inventée. MIT concerne les contributions originales seulement.

[licence.txt](../../licence.txt) conserve intégralement les droits du port amont.
[THIRD_PARTY_NOTICES.md](../../THIRD_PARTY_NOTICES.md) recense les notices examinées :
LVGL, FreeRTOS et ses ports, SDL/sdl2-compat, les bibliothèques intégrées à LVGL,
les fontes et les outils. Les licences OFL des TTF et des ressources générées
restent distinctes de MIT. Les trois TTF originaux et leurs licences sont gardés
pour la reproduction. `node_modules/` n’est pas un élément à publier.

Les sous-modules ne sont pas copiés ni modifiés. L’ancienne entrée `lv_drivers`
dans `.gitmodules`, sans lien Git correspondant, a été retirée. Les deux liens
utilisés restent figés aux mêmes révisions :

| Sous-module | Révision |
| --- | --- |
| `lvgl` | `9373f7cd196b365c23b5370240d3db02251e1203` |
| `FreeRTOS` | `7d6890e6501a014e06d5b1fb97c994a71299c6f5` |

## Exclusions Git et contenu candidat

L’ancienne règle globale excluant tous les dossiers cachés est remplacée par
des règles explicites. Les exclusions couvrent les constructions CMake,
exécutables/objets, caches Python/npm, rapports et journaux, archives temporaires,
credentials et configurations locales de machine. Elles laissent visibles
`.github/`, les éventuels fichiers partagés `.vscode/launch.json`, `tasks.json`,
`extensions.json`, les scripts, les licences et les fichiers de verrouillage.
`simulator.code-workspace`, déjà suivi, reste inchangé et contient F5.
`.env.example` est autorisé mais devra rester sans valeur sensible.

Les **35 contrôles** de chemins exécutés avec `git check-ignore --no-index`
ont confirmé les exclusions et inclusions attendues, notamment :

- Exclusion de `build/`, `bin/`, `node_modules/`, `.env`, credentials cloud,
  fichiers d’assistant locaux, clés privées, rapports, paramètres VS Code locaux
  et `CMakeUserPresets.json`.
- Inclusion des ressources C de polices, TTF, OFL, `AGENTS.md`, `LICENSE`,
  `licence.txt`, `generate.py`, `package-lock.json`, du workspace et des fichiers
  VS Code partagés précités. Les sources `core.c` ne sont pas masquées par une
  règle trop générale de fichiers de crash.

Le contenu public candidat est calculé à partir de **tous les fichiers déjà
suivis plus les fichiers non suivis non ignorés**, sans modifier l’index :

```bash
git ls-files --cached --others --exclude-standard
git status --short --untracked-files=all
git submodule status
```

À la fin de cette mission, la liste contient **55 chemins**, dont les deux liens
de sous-modules et les trois TTF autorisés. Aucun exécutable, objet, archive,
rapport de sanitizer, cache npm ou configuration sensible n’en fait partie.
Aucun fichier candidat ne dépasse 1 Mio. Les sous-modules fourniront leurs
sources et licences lors d’un clonage récursif, sans embarquer leur `.git`.

## Confidentialité et historique

La recherche locale par motifs a couvert les fichiers candidats, `.git/config`
(non publiable), les objets textuels de toutes les références Git et les
métadonnées de commits. Les motifs recherchaient notamment clés privées,
jetons GitHub/services, identifiants AWS, credentials dans les URL, affectations
de secrets et chemins de répertoires personnels.

- **Aucun secret correspondant aux motifs ni chemin personnel détecté** dans
  les contenus examinés. Les résultats de contrôle ne recopient jamais les valeurs.
- Une mention personnelle dans `AGENTS.md` a été rendue générique en conservant
  les règles de communication. Les copyrights et attributions d’auteurs tiers
  restent présents : ils font partie des notices à conserver.
- **8 vérifications synthétiques du détecteur** et **35 contrôles d’exclusions**
  ont été exécutés. L’outil ponctuel et ses résultats détaillés restent hors du
  contenu public, dans l’espace temporaire de la session.
- La branche courante `master` comporte **230 commits**, tous déjà accessibles
  depuis `origin/master` au moment de l’examen. L’examen de **toutes les références**
  porte sur **284 commits** et **236 contenus de fichiers uniques**. Aucune réécriture.
- Les métadonnées contiennent **30 adresses d’auteurs/committeurs amont distinctes**.
  Elles ne sont pas reproduites ici. Publier l’historique existant les conservera.
  L’identité Git utilisée pour le futur premier commit doit aussi être revue
  localement, notamment le choix d’une adresse publique ou masquée.

Limites : une recherche par motifs n’exclut pas tout secret possible. Les
historiques internes des sous-modules publics n’ont pas fait l’objet du même
scan ; leurs révisions, propreté et licences ont été contrôlées. Les répertoires
locaux sensibles ignorés n’ont pas été copiés ni explorés. Aucun outil spécialisé
de type Gitleaks ou TruffleHog n’était disponible. Il reste à relire le diff
effectivement indexé juste avant le futur commit.

## Compilation, tests et sanitizers

Commandes natives exécutées depuis la racine, avec succès :

```bash
cmake -S . -B build
cmake --build build -j 4
ctest --test-dir build --output-on-failure
```

**Résultat : 5/5 tests réussis.** La compilation est incrémentale ; les journaux
de cette mission ne contiennent pas d’avertissement de compilation. Environnement
observé : GCC 16.2.1, CMake 4.4.5, API SDL2 2.32.74 via sdl2-compat. Les tests
conservent les parcours des cinq onglets, les glyphes français, les limites de
libellés à 1280 × 720 et 320 × 480, et les clics/rendus aux trois zooms.

Construction native de test distincte exécutée :

```bash
cmake -S . -B build/sanitizers \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DLV_BUILD_CONF_PATH=tests/lv_conf_sanitizers.h \
  '-DCMAKE_C_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' \
  '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' \
  '-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined'
cmake --build build/sanitizers --target test_meshcore_home test_meshcore_navigation test_meshcore_typography test_simulator -j 4
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 \
  ctest --test-dir build/sanitizers --output-on-failure
```

**Résultat : 5/5 contrôles réussis**, dont quatre exécutables C instrumentés par
ASan/UBSan et vérifiés par LeakSanitizer ; le contrôle Python NFC n’est pas
instrumenté. LeakSanitizer a été exécuté hors sandbox pour éviter la limitation
`ptrace` observée précédemment. L’allocateur C de test rend les allocations LVGL
individuellement visibles. Cela n’instrumente pas le firmware, ne simule pas
l’épuisement mémoire et ne prouve pas l’absence de tout défaut.

`bin/main` a fonctionné deux secondes avec SDL `dummy` et le rendu logiciel,
puis a été arrêté volontairement par `timeout` (code 124). Ce contrôle n’est pas
une inspection visuelle sur le bureau. La configuration F5, les fichiers du
simulateur et les polices n’ont pas été modifiés pendant cette mission.
La reproduction des ressources avec `generate.py --check`, les liens/ancres de
la documentation et `git diff --check` ont aussi été contrôlés.

## État local et décisions restantes

- HEAD reste la base amont `c1ea53e`, branche `master` ; aucun nouveau commit.
- Les modifications des missions précédentes restent non commitées, auxquelles
  s’ajoutent uniquement les fichiers de préparation de publication.
- L’index reste inchangé. Les sous-modules sont propres et leurs révisions inchangées.
- `origin` désigne toujours `https://github.com/lvgl/lv_port_pc_vscode.git`.
  **Ne pas y pousser les modifications MeshCore T5.** Aucun nouveau remote n’est ajouté.
- Confirmer le libellé de copyright, le compte GitHub destinataire et le choix de
  conserver l’historique amont avant toute publication. Une nouvelle racine
  d’historique serait une décision distincte qui n’est ni prise ni appliquée ici.

## Première publication : étapes proposées, non exécutées

Après validation de ce rapport seulement : choisir l’identité Git locale,
confirmer l’attribution de licence et le compte destinataire, puis créer un
dépôt public vide nommé `MeshCore-T5` sur GitHub, sans README/licence automatiques.
Les commandes suivantes préservent l’historique existant ; remplacer le compte
générique par le destinataire validé. Elles ne sont pas exécutées pendant cette mission.

```bash
git status --short --untracked-files=all
git diff --check
git add .gitignore .gitmodules AGENTS.md CMakeLists.txt LICENSE README.md THIRD_PARTY_NOTICES.md assets config docs licence.txt lv_conf.defaults lv_conf.h manifest.json simulator.code-workspace src tests tools
git diff --cached --check
git diff --cached --stat
```

Relire le contenu réellement indexé, vérifier qu’aucun secret ou artefact n’a
été ajouté, puis seulement :

```bash
git commit -m "Prepare MeshCore T5 graphical simulator for initial release"
git branch -M main
git remote rename origin upstream
git remote add origin https://github.com/YOUR_ACCOUNT/MeshCore-T5.git
git push -u origin main
```

Enfin, vérifier depuis un emplacement distinct que le dépôt distant validé se
clone avec ses sous-modules (`git clone --recurse-submodules`), puis relancer la
compilation et les tests. Cette vérification distante sera possible uniquement
après la publication autorisée ; elle n’est pas annoncée comme effectuée ici.
