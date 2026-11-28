---
id: quickstart
title: Repérer vos premiers gros fichiers
description: Analysez un dossier, comparez ses fichiers et conservez un rapport en quelques étapes.
section: Premiers pas
parent: overview
order: 1
previous: overview#getting-started
next: scanning
sourceRevision: 2
---

Repérez les fichiers qui occupent un dossier connu, puis conservez le résultat. Ce tutoriel analyse les métadonnées et exporte un rapport. Pour la corbeille, poursuivez avec [La corbeille et la restauration](doc:recycle-bin).

## Avant de commencer {#prepare}

Utilisez Windows x64 et une copie extraite ou installée de CyDSize. Conservez ses fichiers ensemble. Choisissez un petit dossier local pour le premier essai et un emplacement accessible en écriture pour le rapport. L’application graphique demande les droits administrateur au lancement.

## Installer ou mettre à jour {#installation}

Téléchargez le [setup hors ligne ou le portable géré complet](doc:updates#download). Lancez `CyDSize.exe` ; `Launch-French.cmd` choisit le français. Conservez tout le dossier et son `data/`. Les deux éditions utilisent leur propre moteur CyInstaller. Le [guide des mises à jour](doc:updates) explique les téléchargements privés, la vérification, le déplacement d’un portable et la migration d’une ancienne copie.

## Analyser et examiner {#first-scan}

```steps
{"items":[{"title":"Ouvrir et choisir un dossier","body":"Lancez **CyDSize.exe**, acceptez la demande UAC Windows et appuyez sur **Ctrl+O**. Choisissez votre dossier.","result":"Le chemin choisi apparaît dans la barre du haut et l’analyse démarre. Les compteurs de fichiers et dossiers commencent à évoluer.","troubleshooting":"Si la fenêtre ne s’ouvre pas ou si l’accès échoue, consultez [Démarrage et accès](doc:troubleshooting#startup)."},{"title":"Lire le résultat final","body":"Parcourez les éléments pendant l’analyse, puis attendez l’état final dans la barre du bas. Cliquez sur le compteur d’erreurs s’il apparaît.","result":"Vous obtenez un résultat terminé ou un état partiel explicite avec sa cause. Les totaux décrivent les éléments réellement conservés par cette analyse.","troubleshooting":"Pour un arrêt, des erreurs d’accès ou **Limite atteinte**, consultez [Résultats partiels](doc:troubleshooting#partial)."},{"title":"Repérer un gros fichier","body":"Ouvrez **Plus gros fichiers** pour voir jusqu’à 200 fichiers triés par taille. Sélectionnez-en un et choisissez **Afficher dans l’Explorateur** pour examiner son emplacement.","result":"L’Explorateur Windows révèle le fichier choisi. Sa taille logique décrit sa longueur et peut différer de l’espace occupé sur le disque.","troubleshooting":"Pour un écart avec l’espace utilisé du lecteur Windows, consultez [Comprendre les tailles](doc:sizes#capacity)."}]}
```

## Affiner le résultat {#filter}

Ouvrez **Types de fichiers**, recherchez une extension présente dans votre analyse, sélectionnez-la et cliquez sur **Voir les fichiers**. Dans l’explorateur, choisissez **Vue dossier** et double-cliquez sur un dossier contenant des résultats. Utilisez **Retour** pour revenir.

**Résultat attendu :** la liste affiche les types choisis et les dossiers qui mènent aux fichiers correspondants. Avec **Base des pourcentages → Contenu filtré**, les tailles et les parts portent sur les fichiers correspondants dans le dossier ouvert. Un dossier peut rester visible parce qu’il contient des descendants correspondants.

Choisissez **Réinitialiser les filtres** pour afficher tous les types et effacer la recherche de noms. Consultez [Pourcentages et carte](doc:sizes#map) pour un exemple chiffré.

## Conserver un rapport {#report}

Après la fin ou l’arrêt de l’analyse, appuyez sur **Ctrl+E**, choisissez une destination CSV et enregistrez. Ouvrez le fichier dans un tableur compatible UTF-8.

**Résultat attendu :** le CSV contient chaque entrée conservée, avec les nombres exacts d’octets et l’état de l’analyse. Les filtres de l’explorateur ne restreignent pas cet export. Une analyse arrêtée ou incomplète reste identifiée comme partielle. Consultez [Exporter](doc:scanning#export) pour les différences entre CSV et JSON.

Pour l’analyse suivante, utilisez **F5** pour actualiser le chemin courant ou **Ctrl+O** pour choisir un autre dossier.
