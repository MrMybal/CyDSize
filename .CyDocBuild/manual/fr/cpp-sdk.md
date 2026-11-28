---
id: cpp-sdk
title: Référence du SDK C++
description: Intégrez le moteur, suivez les résultats et exportez les rapports.
section: Intégration
parent: automation
kind: api
order: 8
previous: automation
next:
sourceRevision: 4
---

## Lier la bibliothèque {#link}

Le dossier `sdk/cpp` contient les en-têtes, une bibliothèque statique Release x64 et un paquet CMake. Utilisez un projet C++17 MSVC x64 avec le runtime C statique (`CMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded`). Faites pointer `CMAKE_PREFIX_PATH` vers `sdk/cpp`, puis liez la cible exportée :

```cmake
find_package(CyDSize CONFIG REQUIRED)
target_link_libraries(my_application PRIVATE CyDSize::Core)
```

Le moteur ne dépend ni d’ImGui ni de CyUI. L’application graphique utilise CyUI séparément.

## Cycle de vie d’une analyse {#lifecycle}

```cpp
#include <cydsize/scanner.hpp>

cydsize::Scanner scanner;
cydsize::ScanOptions options;
options.threads = 2;
options.max_nodes = 80000000;
scanner.start(L"D:\\Projets", options);
scanner.wait();
scanner.visit([](const cydsize::ScanResult& result) {
    cydsize::write_json(result, L"rapport.json");
});
```

`start(root, options)` valide la cible et démarre le parcours asynchrone. Cette méthode lève une exception pour des options incorrectes, une cible absente, un fichier ou une racine qui est un point de réanalyse. `cancel()` demande l’annulation et `wait()` attend la fin du thread. La destruction annule et attend automatiquement. `running()` permet de consulter l’activité.

`Scanner` a un propriétaire unique : appelez `start` et `wait` depuis le thread propriétaire. `cancel`, `running`, `visit` et `snapshot` peuvent être utilisés pendant le scan. Un second lancement pendant une analyse est refusé. Un moteur arrêté est réutilisable.

## Consulter les résultats {#results}

`visit(callback)` prend un verrou partagé et prête un `ScanResult` cohérent. Ne conservez pas de références après la fonction et n’y appelez pas de méthodes du moteur. Gardez les fonctions courtes pour laisser progresser le parcours.

`snapshot()` copie le résultat complet et peut coûter cher avec des millions d’entrées. Utilisez-le lorsqu’une copie indépendante est nécessaire, notamment après la fin.

`ScanResult.nodes[0]` est la racine. Chaque nœud contient un `name` UTF-8, un identifiant parent, les identifiants enfants, `bytes`, les compteurs descendants `files` et `folders`, une date de modification Unix et les indicateurs de dossier, réanalyse et accès. Les identifiants ne sont valables que dans cette analyse. `result.path(id)` reconstitue un chemin natif absolu.

`ScanResult.state` vaut `idle`, `running`, `completed`, `cancelled`, `failed` ou `limited`. `partial()` vaut vrai pour une analyse inachevée, limitée ou en échec, ainsi que pour une analyse achevée avec des erreurs d’accès. Vérifiez `issue_count`, `issues` et `skipped_links` avant de considérer les totaux comme exhaustifs.

## Rapports et utilitaires {#reports}

| API | Contrat |
| --- | --- |
| `drives()` | Chemins de volumes Windows, noms, système de fichiers, capacité et octets libres |
| `largest_files(result, limit)` | Identifiants des fichiers triés par taille logique décroissante |
| `format_bytes(bytes)` | Taille lisible en unités binaires |
| `summary_json(result, limit)` | Résumé JSON avec listes bornées |
| `write_json(result, output, limit)` | Écriture du même résumé en JSON UTF-8 |
| `write_csv(result, output)` | Écriture de tous les nœuds en CSV UTF-8 avec BOM |

Les listes des rapports sont limitées par défaut à 100 entrées. Pendant l’analyse, `top_files` est un tas minimal, pas une liste triée ; utilisez `largest_files`. Les fonctions d’export remplacent leur destination et lèvent une exception en cas d’erreur d’écriture. Consultez [Comprendre les tailles](doc:sizes) pour les règles de comptage.

## File de corbeille {#recycle-api}

Pour programmer le recyclage d’un fichier analysé, transmettez `Node::modified_filetime` dans `TrashRequest::expected_filetime` avec sa taille exacte `bytes`. La file vérifie la taille et la date Windows en unités de 100 ns avant le recyclage. Laissez ce champ à zéro pour les dossiers. Recompilez les applications C++ avec les en-têtes et la bibliothèque statique provenant de la même compilation.

Incluez `<cydsize/trash.hpp>` et liez la même cible `CyDSize::Core`. `TrashQueue(state_directory, grace_seconds = 10)` démarre son propre thread COM et charge son journal en arrière-plan. `snapshot()` retourne les états, chemins, dates, erreurs et les indicateurs `ready`, `paused` et `storage_error`. `revision()` permet d’éviter de recopier un résultat inchangé.

`enqueue(vector<TrashRequest>)` programme des chemins et retourne les identifiants des tâches. Chaque demande peut fournir la taille logique et la date Unix `expected_modified` de l’analyse. Les sélections parent/enfant sont dédupliquées. `cancel(id)` annule une tâche en attente, `restore(id)` programme la restauration d’un élément de la corbeille et `pause(bool)` contrôle la file. `TrashEntry.in_bin` reste vrai après l’échec ou l’annulation d’une restauration pour autoriser un nouvel essai. Les méthodes sont utilisables depuis plusieurs threads ; la destruction arrête le worker et conserve les tâches en attente.

`restore_many(ids)` programme un groupe d’éléments en plaçant les dossiers parents avant leurs enfants recyclés séparément. Les tâches sont traitées dans leur ordre de soumission.

La file doit être prête et son historique accessible en écriture avant l’ajout de tâches. Les opérations Windows, la validation des sources et les écritures durables se déroulent dans le worker. La réouverture de tâches en attente suspend leur exécution. La file ne remplace pas les destinations de restauration et ne passe pas en suppression définitive. Consultez [le guide](doc:recycle-bin) pour les limites de prise en charge et de récupération.
