---
id: sizes
title: Comprendre les tailles
description: Taille logique, capacité des lecteurs, liens et carte de l’espace.
section: Guides
order: 2
sourceRevision: 2
---

## Taille logique {#logical}

CyDSize mesure la longueur logique annoncée par l’entrée de chaque fichier dans son répertoire. La taille d’un dossier est la somme de tous les fichiers ordinaires découverts dessous. Elle ne mesure pas les clusters réellement alloués sur le disque.

L’interface utilise des unités binaires : 1 KiB = 1 024 octets, 1 MiB = 1 024 KiB et 1 GiB = 1 024 MiB. Le JSON et le CSV conservent les nombres exacts d’octets.

Un fichier compressé peut occuper moins d’espace que sa longueur logique. Un fichier creux peut avoir une grande taille logique et peu de stockage alloué. Plusieurs liens physiques vers un même fichier sont comptés par entrée : leurs données peuvent donc être comptées plusieurs fois. Les points de réanalyse, dont les fichiers disponibles dans le cloud, sont ignorés et comptés séparément.

## Capacité des lecteurs {#capacity}

La capacité et l’espace libre affichés dans la barre latérale proviennent des informations de volume Windows, relevées à l’ouverture de l’application. Ils incluent les métadonnées du système de fichiers et les données que l’analyse ne peut pas forcément lire. Redémarrez l’application pour actualiser ces indicateurs.

Le total analysé peut différer de l’espace utilisé à cause des refus d’accès, des liens ignorés, des métadonnées du système de fichiers, de la compression, des fichiers creux, des liens physiques et des modifications survenant pendant l’analyse. Le parcours reflète un système vivant, pas un instantané figé.

## Pourcentages et carte {#map}

La colonne **Part** compare chaque élément au dossier d’exploration courant. En **Vue dossier**, ouvrir un dossier recalcule la part de chaque enfant dans ce dossier, y compris dans les détails de sélection. En arborescence, les détails de sélection comparent l’élément à la totalité de l’analyse. Le filtre ne modifie pas le total du dossier utilisé comme dénominateur. La carte représente les enfants immédiats du dossier courant. Une taille nulle n’a pas de surface visible. Les couleurs distinguent les éléments sans indiquer si leur suppression est sûre.

La carte affiche au maximum 128 éléments individuels. Les autres petites entrées sont regroupées dans **Autres éléments**, en conservant leur surface cumulée. L’arborescence et le CSV contiennent toujours toutes les entrées conservées.

CyDSize utilise le parcours ordinaire des répertoires. Il ne s’appuie pas sur un index MFT/USN NTFS et ne promet pas la même vitesse sur un disque entier qu’un analyseur spécialisé utilisant cet index. La durée dépend du nombre d’entrées, de la latence du stockage et des autorisations.
