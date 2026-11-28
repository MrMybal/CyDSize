---
id: sizes
title: Comprendre les tailles
description: Taille logique, capacité des lecteurs, liens et carte de l’espace.
section: Guides
parent: scanning
order: 3
previous: scanning
next: recycle-bin
sourceRevision: 4
---

## Taille logique {#logical}

CyDSize mesure la longueur logique annoncée par l’entrée de chaque fichier dans son répertoire. La taille d’un dossier est la somme de tous les fichiers ordinaires découverts dessous. Elle ne mesure pas les clusters réellement alloués sur le disque.

L’interface utilise des unités binaires : 1 KiB = 1 024 octets, 1 MiB = 1 024 KiB et 1 GiB = 1 024 MiB. Le JSON et le CSV conservent les nombres exacts d’octets.

Un fichier compressé peut occuper moins d’espace que sa longueur logique. Un fichier creux peut avoir une grande taille logique et peu de stockage alloué. Plusieurs liens physiques vers un même fichier sont comptés par entrée : leurs données peuvent donc être comptées plusieurs fois. Les points de réanalyse, dont les fichiers disponibles dans le cloud, sont ignorés et comptés séparément.

## Capacité des lecteurs {#capacity}

La capacité et l’espace libre affichés dans la barre latérale proviennent des informations de volume Windows, relevées à l’ouverture de l’application. Ils incluent les métadonnées du système de fichiers et les données que l’analyse ne peut pas forcément lire. Redémarrez l’application pour actualiser ces indicateurs.

Le total analysé peut différer de l’espace utilisé à cause des refus d’accès, des liens ignorés, des métadonnées du système de fichiers, de la compression, des fichiers creux, des liens physiques et des modifications survenant pendant l’analyse. Le parcours reflète un système vivant, pas un instantané figé.

## Pourcentages et carte {#map}

Le réglage **Base des pourcentages** s’applique à la colonne Part de l’explorateur et aux détails de sélection, en arborescence comme en vue dossier. Son dénominateur s’affiche au-dessus de la liste.

- **Contenu filtré** (par défaut) : avec un filtre d’extensions ou de noms, seuls les fichiers ordinaires correspondants sont comptés. Les tailles des dossiers additionnent leurs descendants correspondants, la colonne devient **Taille correspondante**, et le dénominateur est le total correspondant dans le dossier ouvert. Sans filtre, le total complet de ce dossier est utilisé.
- **Dossier complet** : utilise les tailles complètes des éléments et le total complet du dossier ouvert, y compris les fichiers masqués par les filtres.
- **Analyse complète** : utilise les tailles complètes et le total de la racine de l’analyse, quel que soit le dossier exploré.

Par exemple, si un dossier contient 6 KiB de PNG et 3 KiB de texte, plus 5 KiB d’autres données, filtrer PNG et texte donne 66,7 % et 33,3 % avec **Contenu filtré**. **Dossier complet** inclut les 14 KiB dans son dénominateur. Les ancêtres et descendants de l’arborescence se recouvrent : additionner toutes ses lignes visibles peut donc dépasser 100 %. La vue dossier affiche seulement les enfants immédiats.

| Base (filtre PNG + texte) | Part PNG | Part texte | Dénominateur |
| --- | --- | --- | --- |
| Contenu filtré | 6 / 9 = 66,7 % | 3 / 9 = 33,3 % | 9 KiB de fichiers correspondants |
| Dossier complet | 6 / 14 = 42,9 % | 3 / 14 = 21,4 % | 14 KiB incluant les types masqués |
| Analyse complète | 6 / total analysé | 3 / total analysé | Total à la racine de l’analyse |

```diagram
{"type":"flow","title":"Choisir le dénominateur des pourcentages","description":"Le filtre choisit les entrées visibles. La base choisit les octets correspondants, tous les octets du dossier ouvert ou tous les octets à la racine de l’analyse.","nodes":[{"id":"folder","label":"Dossier ouvert : 14 KiB","x":20,"y":150},{"id":"filtered","label":"Contenu filtré : 9 KiB","x":340,"y":20,"href":"doc:sizes#map"},{"id":"whole","label":"Dossier complet : 14 KiB","x":340,"y":150},{"id":"scan","label":"Analyse : total racine","x":340,"y":280}],"edges":[{"from":"folder","to":"filtered"},{"from":"folder","to":"whole"},{"from":"folder","to":"scan"}]}
```

La carte représente les enfants immédiats du dossier courant autorisés par les filtres. Leurs surfaces suivent les tailles affichées dans la liste et remplissent le panneau. Une taille nulle n’a pas de surface visible. Les couleurs distinguent les éléments sans indiquer si leur suppression est sûre. Chaque élément sélectionné reçoit un contour d’accent ; sa barre de part utilise le même accent de sélection. Le texte apparaît à côté des barres et utilise une couleur contrastée sur les rectangles de la carte.

La carte affiche au maximum 128 éléments individuels. Les autres petites entrées sont regroupées dans **Autres éléments**, en conservant leur surface cumulée. L’arborescence et le CSV contiennent toujours toutes les entrées conservées.

CyDSize utilise le parcours ordinaire des répertoires. Il ne s’appuie pas sur un index MFT/USN NTFS et ne promet pas la même vitesse sur un disque entier qu’un analyseur spécialisé utilisant cet index. La durée dépend du nombre d’entrées, de la latence du stockage et des autorisations.
