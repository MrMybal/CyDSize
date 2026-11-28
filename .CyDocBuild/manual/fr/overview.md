---
id: overview
title: Bienvenue dans CyDSize
description: Repérez les dossiers et fichiers qui occupent vos lecteurs Windows.
section: Premiers pas
order: 0
previous:
next: quickstart
sourceRevision: 10
---

## Votre disque en un coup d’œil {#getting-started}

CyDSize aide à repérer les fichiers et dossiers qui occupent de l’espace sous Windows. Il analyse les métadonnées des fichiers, permet de parcourir les résultats à mesure de leur arrivée et peut programmer la mise à la corbeille des éléments inutiles. Il mesure les longueurs logiques ; un élément volumineux n’est pas nécessairement supprimable sans risque.

| Vous souhaitez… | Commencez par |
| --- | --- |
| Repérer de gros fichiers pour la première fois | [Première analyse guidée](doc:quickstart) |
| Installer, actualiser ou déplacer un portable | [Guide de distribution et de mise à jour](doc:updates) |
| Comprendre la progression, les filtres ou les exports | [Lancer une analyse](doc:scanning) |
| Expliquer une taille ou un pourcentage | [Comprendre les tailles](doc:sizes) |
| Recycler, annuler ou restaurer | [Guide de la corbeille](doc:recycle-bin) |
| Résoudre un résultat inattendu | [Dépannage](doc:troubleshooting) |
| Utiliser un assistant, un script ou un SDK | [Choisir une intégration](doc:automation#choose) |

Pour une analyse rapide :

1. Ouvrez **CyDSize.exe** et acceptez la demande UAC Windows. Les droits administrateur sont obligatoires ; si l’élévation est refusée, l’application ne démarre pas.
2. Sélectionnez un lecteur dans **Lecteur**, en haut, puis cliquez sur **Analyser**, ou utilisez le bouton de dossier. Vous pouvez aussi saisir un chemin et appuyer sur Entrée.
3. Parcourez la liste des fichiers et dossiers qui occupe l’espace de travail. Les éléments volumineux ressortent en triant la colonne **Taille logique**.
4. Ouvrez **Plus gros fichiers** pour voir les 200 fichiers les plus volumineux, ou **Types de fichiers** pour comparer les extensions.

Vous pouvez sélectionner plusieurs fichiers ou dossiers et les envoyer à la corbeille Windows dans une file d’arrière-plan annulable. Un historique persistant permet de les restaurer ensuite. Consultez [La corbeille et la restauration](doc:recycle-bin). **Afficher dans l’Explorateur** retrouve un élément dans Windows.

## Explorer les résultats {#explore}

```image
{"id":"explorer-overview","src":"assets/explorer-fr.png","alt":"Explorateur CyDSize en français avec les tailles, les parts et la barre d’état de l’analyse.","title":"Lire les résultats dans l’explorateur","controls":"minimal"}
```

L’explorateur est l’espace de travail principal. Commencez par la liste ; ouvrez la carte ou les détails lorsqu’ils servent votre tâche.

Choisissez **Arborescence** pour développer les dossiers avec leurs flèches, ou **Vue dossier** pour ne voir que le contenu du dossier courant. Double-cliquez sur un dossier pour y entrer. **Retour** (Alt+Gauche) revient au dossier précédemment visité ; la flèche vers le haut (Alt+Haut) ouvre son parent et le bouton d’accueil revient à la racine de l’analyse. Le mode de vue est mémorisé.

Dans **Types de fichiers**, recherchez une extension et cochez plusieurs types pour les combiner. Double-cliquez sur un type, ou cliquez sur **Voir les fichiers**, pour ouvrir l’explorateur avec les types sélectionnés. **Réinitialiser les filtres** efface les types sélectionnés et la recherche de noms. L’arborescence conserve les dossiers ancêtres des fichiers correspondants. Un clic droit permet de copier le chemin, d’afficher l’élément dans l’Explorateur Windows, d’explorer le dossier ou d’accéder aux actions de corbeille. **Analyser / Arrêter** garde la même place dans la barre du haut et contrôle toujours l’analyse.

Les dossiers utilisent une icône jaune pleine avec un onglet ; les fichiers une page bleue au coin replié. Toutes les lignes sélectionnées utilisent la couleur d’accent dans leur barre de part et un contour sur leur rectangle dans la carte. Les pourcentages apparaissent à côté des barres sur un fond uni. Le texte de la carte s’adapte au fond des rectangles dans les cinq thèmes.

**Base des pourcentages**, au-dessus de la liste, propose **Contenu filtré** (par défaut), **Dossier complet** ou **Analyse complète**. Le dénominateur s’affiche à côté du choix, qui est mémorisé. Consultez [Comprendre les tailles](doc:sizes#map) pour les règles de calcul.

L’entrée **Demander à l’IA** ouvre le chat dans CyDSize avec les métadonnées de l’élément. La barre latérale ouvre le même panneau. Consultez [Configurer l’assistant](doc:automation#assistant).

La barre d’état, sur une ligne tout en bas, affiche l’état de l’analyse, la taille logique totale, les compteurs de fichiers/dossiers et la durée. Le compteur d’erreurs ouvre **Erreurs d’analyse**. Le dossier en cours de lecture apparaît dans la place restante ou son infobulle.

**Carte de l’espace** et **Détails** sont des onglets bascules au-dessus de la liste. Les deux panneaux sont masqués au départ pour laisser toute la place à la liste. Cliquez sur un onglet pour afficher/masquer son panneau, ou sur sa croix de fermeture. Le choix est conservé dans les préférences. **Détails** affiche la taille, le chemin et les compteurs de l’élément sélectionné.

La carte représente les enfants immédiats du dossier courant ; la surface de chaque rectangle correspond à sa taille logique. Cliquez sur un rectangle pour le sélectionner. Double-cliquez sur un dossier pour y entrer. La flèche vers le haut revient au parent ; le bouton d’accueil revient à la racine de l’analyse.

Consultez [Lancer une analyse](doc:scanning) pour la progression et les erreurs d’accès, puis [Comprendre les tailles](doc:sizes) pour distinguer taille logique et espace réellement occupé.

## Raccourcis clavier {#shortcuts}

| Raccourci | Action |
| --- | --- |
| Ctrl+O | Choisir et analyser un dossier |
| F5 | Relancer l’analyse du chemin courant |
| Ctrl+E | Exporter une analyse terminée ou arrêtée en CSV |
| Alt+Haut | Revenir au dossier parent dans l’explorateur |
| Alt+Gauche | Revenir au dossier précédemment visité |
| Alt+Entrée | Ouvrir les propriétés Windows de l’élément sélectionné |
| F1 | Ouvrir ce manuel |
| Ctrl+clic / Maj+clic | Ajouter ou retirer un élément / sélectionner une plage visible |
| Ctrl+A | Sélectionner les lignes courantes ou la liste des gros fichiers |
| Suppr | Programmer la mise à la corbeille de la sélection |

Les raccourcis sont suspendus lorsqu’un champ de texte est actif.

## Personnaliser l’application {#options}

Dans **Options**, choisissez le français ou l’anglais, l’un des cinq thèmes CyUI et la taille du texte. L’anglais est la langue initiale ; vous pouvez aussi choisir la langue au lancement avec `--lang fr`. Les préférences sont enregistrées dans `data/preferences.json` à côté de l’exécutable.

Vous pouvez enregistrer le chemin courant, le nombre de threads et la limite d’éléments dans une configuration JSON. Le chargement remplit les paramètres sans lancer d’analyse.

Dans **Options → Explorateur Windows**, ajoutez ou retirez **CyDSize get** du menu contextuel de l’utilisateur Windows courant. Cette entrée lance une analyse avec élévation du dossier, du lecteur ou du fond de dossier choisi. Sous Windows 11, elle se trouve dans **Afficher plus d’options**. Ajoutez-la depuis le dossier portable que vous comptez conserver ; si vous déplacez l’application, ajoutez-la de nouveau depuis son nouvel emplacement.

Pour les scripts et les assistants, consultez [MCP, CLI et Python](doc:automation) et le [SDK C++](doc:cpp-sdk).

## Lire ce manuel {#manual}

Appuyez sur **F1** ou ouvrez **Documentation/Documentation.html** avec son dossier **DocData/** complet. La lecture fonctionne hors ligne. Utilisez l’arbre des sujets ou **Ctrl+K** pour rechercher ; les résultats peuvent mener directement à la section correspondante. Le fil d’Ariane situe le sujet, tandis que les liens précédent/suivant suivent le parcours conseillé. Passez de l’anglais au français en conservant le sujet et la section. **Mon espace** regroupe les favoris et notes de votre navigateur.

CyDSize et ses SDK sont distribués sous GNU GPLv3 (`GPL-3.0-only`). Copyright (C) 2026 CyDSize contributors. La redistribution et la modification sont permises selon cette licence ; le logiciel est fourni sans garantie. **Options → Licences** ouvre le texte intégral de la licence de l’application. Les dépendances conservent leurs propres notices.
