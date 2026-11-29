---
id: updates
title: Installer, actualiser ou déplacer CyDSize
description: Choisissez le setup ou le portable autonome, conservez vos données et récupérez une version précédente.
section: Premiers pas
parent: overview
order: 1.5
previous: quickstart#installation
next: quickstart#first-scan
sourceRevision: 3
---

## Choisir une distribution Windows x64 {#download}

Téléchargez depuis la [release CyDSize 0.2.11](https://github.com/MrMybal/CyDSize/releases/tag/v0.2.11). Cette version de développement prend en charge Windows x64 ; elle ne fournit pas de build Linux. Le dépôt privé exige un compte GitHub autorisé pour les téléchargements manuels.

| Fichier | Utilisation |
| --- | --- |
| `CyDSize-0.2.11-win-x64-setup.exe` | Installateur hors ligne complet pour l’utilisateur Windows courant. |
| `CyDSize-0.2.11-win-x64-portable.zip` | Portable complet : extrayez toute l’archive dans son propre dossier. |
| `*-portable-payload.zip` et `CyDSize-0.2.11-win-x64.zip` | Payloads de mise à jour CyInstaller ; utilisez le portable complet ou le setup pour commencer à utiliser l’application. |

Le setup propose `%LOCALAPPDATA%\Programs\CyDSize` pour l’utilisateur courant et permet de choisir un autre dossier avec les droits d’écriture nécessaires. Program Files n’est pas imposé. L’application, le dossier final par défaut, le raccourci du menu Démarrer et l’entrée de désinstallation Windows portent le nom **CyDSize**. Choisissez un dossier vide pour une installation neuve ; migrez d’abord un ancien dossier occupé.

Dans les deux éditions, lancez `CyDSize.exe` et acceptez l’élévation Windows. Le portable contient aussi `Launch-French.cmd` et l’outil de mise à jour autonome **CyInstallerUpdate.exe**. Conservez tout le dossier extrait ensemble.

## Conserver les données et déplacer un portable {#data}

Les préférences restent dans `data/preferences.json`, l’historique de corbeille dans `data/trash/` et les données de l’assistant dans `data/assistant/`, à côté de l’exécutable. Chaque portable possède ses propres données et son moteur/état local `_cyinstall/`. Fermez CyDSize avant de déplacer son dossier complet. Lancez l’exécutable depuis son nouvel emplacement ; l’updater résout les chemins relatifs de cette copie.

CyInstaller conserve `data/` pendant les mises à jour et retours arrière. Gardez une sauvegarde distincte de ce dossier. Une mise à jour ne récupère pas les éléments retirés de la corbeille Windows. Ajoutez de nouveau l’[entrée du menu contextuel de l’Explorateur Windows](doc:overview#options) après un déplacement.

## Rechercher et appliquer une mise à jour {#check}

Ouvrez **Options → Mises à jour → Rechercher des mises à jour**. Les copies installées et les portables gérés utilisent leur propre moteur CyInstaller. Un client externe peut demander la même fenêtre avec `desktop_action` et `action: check_updates` ; les profils contrôlés exigent une confirmation dans CyDSize.

`desktop_state` contient un objet `updates` avec l’état du moteur, son code/message de résultat, son activité et la version disponible. Il permet de distinguer une recherche en échec d’un résultat à jour.

```steps
{"items":[{"title":"Examiner la version disponible","body":"Lisez la version et les notes dans la fenêtre CyInstaller. Choisissez **Plus tard** pour continuer à travailler.","result":"CyDSize reste ouvert si vous reportez la mise à jour."},{"title":"Accepter la mise à jour","body":"Laissez CyInstaller télécharger et vérifier la mise à jour. Autorisez la fermeture normale de CyDSize lorsqu’elle est demandée ; ses préférences et l’historique des tâches suivent l’enregistrement habituel à la fermeture.","result":"CyInstaller remplace les fichiers gérés, puis relance CyDSize avec l’information de version précédente."},{"title":"Confirmer le bon démarrage","body":"Laissez l’application s’initialiser et vérifiez votre langue, vos préférences et l’historique des tâches.","result":"CyDSize confirme le démarrage à CyInstaller seulement après l’initialisation de son interface et de ses données. Vos données restent dans la même copie."}]}
```

L’updater portable autonome ouvre le même parcours CyInstaller lorsque CyDSize est fermé. Une copie installée et un autre portable restent indépendants.

## Comprendre la vérification et les téléchargements privés {#verification}

Cette release utilise explicitement le **mode de vérification GitHub** : le dépôt configuré, HTTPS et les empreintes SHA-256 fournissent les contrôles de téléchargement et d’intégrité. Elle n’a pas de signature cryptographique de l’éditeur et ne demande aucune clé. Un payload modifié est refusé. Conservez le `SHA256SUMS.txt` de la release pour vérifier indépendamment les paquets téléchargés.

Les recherches et téléchargements en ligne de CyInstaller exigent des assets accessibles sans authentification. **Ils sont indisponibles tant que ce dépôt de distribution reste privé.** Aucun jeton GitHub n’est stocké dans CyDSize. Téléchargez plutôt le setup ou le portable complet manuellement avec votre compte GitHub autorisé. Une erreur de recherche en ligne ne signifie pas « à jour ».

## Migrer une ancienne copie {#migration}

Pour un portable non géré, fermez-le, extrayez le nouveau portable complet dans un dossier vide distinct et copiez uniquement son dossier `data/` dans le nouveau dossier avant le lancement. Conservez l’ancien dossier jusqu’à validation de la nouvelle copie. Ne transférez pas un ancien dossier `_cyinstall/`.

Les anciens builds **locaux** de l’installateur 0.2.10 utilisaient Ed25519. Aucune release correspondante n’a été publiée dans ce dépôt, mais une installation issue de ces setups conserve sa politique de confiance signée. Une installation ayant adopté Ed25519 ou une autorité racine refuse un retour au mode GitHub par mise à jour ordinaire. Préservez cette politique.

Pour migrer sans la remplacer, utilisez le nouveau portable géré dans un dossier distinct et transférez le dossier `data/` sauvegardé. Si vous préférez l’édition installée, sauvegardez `data/`, désinstallez l’ancienne installation enregistrée en conservant ses données, puis utilisez le nouveau setup dans un dossier vide et restaurez votre sauvegarde. Gardez l’ancien setup de confiance et la sauvegarde jusqu’à validation. N’effacez et ne modifiez pas un reçu pour contourner la vérification.

Changer le dossier par défaut concerne uniquement les nouvelles installations. Une copie gérée existante conserve son chemin enregistré, y compris un ancien dossier personnalisé. Pour déplacer une copie installée, fermez-la, sauvegardez `data/` hors du dossier du programme, désinstallez par son entrée CyInstaller enregistrée en conservant les données, puis installez dans la destination vide choisie et restaurez la sauvegarde. Si les données conservées occupent encore la cible souhaitée, préservez-les hors de ce dossier et vérifiez que la cible est vide avant le setup. Ne renommez jamais manuellement le dossier installé et ne modifiez pas les chemins de son reçu ou du registre. Cette correction de paquetage conserve la version 0.2.11 et ne déclenche pas de mise à jour en ligne vers la même version.

## Revenir en arrière ou récupérer {#recovery}

CyInstaller conserve une version précédente après une mise à jour gérée réussie. Sa fenêtre de récupération au démarrage propose un retour arrière si la nouvelle version ne peut pas être confirmée ; cette action conserve les données utilisateur. Aucune version précédente n’existe juste après une installation neuve ou une première extraction du portable.

Conservez le dossier complet et les erreurs si une opération échoue. Un échec d’intégrité laisse la mise à jour inappliquée. Consultez le [dépannage](doc:troubleshooting) pour les problèmes d’application ou de données. Pour un échec de téléchargement dû au dépôt privé, utilisez la procédure manuelle ci-dessus.
