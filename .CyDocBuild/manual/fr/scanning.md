---
id: scanning
title: Lancer une analyse
description: Suivre la progression, arrêter une analyse et comprendre les résultats partiels.
section: Guides
order: 2
previous: quickstart
next: sizes
sourceRevision: 6
---

## Démarrer et suivre l’analyse {#start}

Choisissez un lecteur ou un dossier. CyDSize parcourt les métadonnées des répertoires dans des threads d’arrière-plan, sans lire le contenu des fichiers. La taille et les nombres de fichiers et dossiers évoluent par lots. La barre de progression reste indéterminée : le nombre de dossiers n’est pas connu avant la fin du parcours.

Vous pouvez explorer les résultats pendant l’analyse. Leur ordre est rafraîchi périodiquement ; les nouvelles entrées peuvent apparaître après un bref délai. Une taille nulle est normale pour un fichier vide, un dossier vide ou un lien ignoré.

La recherche porte sur les noms des fichiers et dossiers, sans distinguer les majuscules ASCII. Les ancêtres d’un élément correspondant restent visibles. **Dossiers uniquement** masque les fichiers. Cliquez sur le titre d’une colonne pour trier et recliquez pour inverser le sens.

La page **Types de fichiers** possède sa recherche d’extensions et une case à cocher par type. Les extensions sélectionnées sont combinées par OU, puis combinées par ET avec la recherche de noms de l’explorateur. **Sans extension** inclut les fichiers sans extension. Le filtre couvre les descendants de toute l’analyse : l’arborescence conserve leurs chemins, tandis que la vue dossier affiche les fichiers immédiats correspondants et les dossiers contenant des résultats. Le filtrage avance par petits lots avec une progression pour que les commandes restent réactives. **Réinitialiser les filtres** efface les noms recherchés et les types sélectionnés.

Avec **Base des pourcentages → Contenu filtré**, les tailles des dossiers additionnent leurs descendants correspondants et la colonne devient **Taille correspondante**. **Dossier complet** et **Analyse complète** conservent les tailles analysées complètes. Consultez l’[exemple chiffré](doc:sizes#map). Lorsqu’un filtre est actif, la mise à la corbeille et Ctrl+A portent sur les fichiers ; la mise à la corbeille des dossiers est désactivée pour exclure les fichiers masqués qui ne correspondent pas. Effacez les filtres pour mettre des dossiers à la corbeille.

## Arrêter ou recommencer {#stop}

**Arrêter** demande l’annulation. Les lots en cours se terminent, les threads quittent et les résultats conservés sont explicitement marqués comme incomplets. Vous pouvez exporter ces résultats partiels après l’arrêt. **F5** relance une nouvelle analyse du chemin de la barre d’outils.

Dans **Options → Paramètres de l’analyse**, **Threads d’analyse automatiques** est activé par défaut. Il choisit un thread pour les disques sensibles aux déplacements de tête, jusqu’à huit pour les stockages de type SSD et jusqu’à quatre si Windows ne reconnaît pas ce comportement, sans dépasser le nombre de threads CPU. Les partages réseau utilisent jusqu’à deux threads. Désactivez-le pour choisir manuellement de 1 à 8 threads. L’ancien défaut de deux threads passe en automatique ; les valeurs personnalisées et les anciennes configurations chargées explicitement restent manuelles. Les changements s’appliquent à l’analyse suivante.

Les métadonnées sont lues par lots de 64 Kio, avec des buffers réutilisés et moins de verrouillages pour la progression. Les pilotes incompatibles utilisent le parcours Windows de repli. La CLI choisit automatiquement le parallélisme sauf avec **--threads 1..8** ; **--threads auto** l’active explicitement. **--compatible-reader** force le parcours de repli pour le diagnostic. Le SDK C++ expose `automatic_threads` et `bulk_directory_reads` dans `ScanOptions` ; les nombres de threads Python/MCP explicites sont conservés.

La limite d’éléments borne le nombre d’entrées conservées en mémoire. Elle vaut initialement 80 000 000. Lorsqu’elle est atteinte, l’analyse s’arrête avec l’état **Limite atteinte**, sans annoncer une fin complète. Une grande analyse peut consommer beaucoup de mémoire ; réduisez son périmètre si nécessaire.

Lors d’une mise à jour depuis l’ancien réglage par défaut de 8 000 000, la valeur enregistrée passe automatiquement à 80 000 000 au lancement. Les autres limites personnalisées et les configurations d’analyse chargées explicitement sont conservées. L’application enregistre le défaut courant avec les préférences : un choix ultérieur volontaire de 8 000 000 sera donc conservé également.

## Dossiers protégés et liens {#access}

Les refus d’accès, les éléments disparus et les autres erreurs de parcours figurent dans **Erreurs d’analyse**. Une analyse achevée avec des erreurs reste partielle. Les détails des 2 000 premières erreurs sont conservés ; le compteur inclut toutes les erreurs signalées.

L’application graphique exige les droits administrateur via la demande UAC Windows au lancement. Certains dossiers système restent inaccessibles selon les règles de sécurité de Windows ; ces erreurs sont signalées sans arrêter le reste de l’analyse. La CLI et le MCP héritent des droits du processus qui les lance : utilisez un terminal ou un hôte élevé si nécessaire.

Une entrée dont le nom contient de l’UTF-16 invalide est ignorée et signalée avec l’erreur 1113, sans interrompre toute l’analyse. Son chemin de diagnostic utilise un caractère de remplacement uniquement pour l’affichage. Elle est exclue des totaux et des résultats sélectionnables pour qu’aucune mise à la corbeille n’utilise un chemin approximatif. Les noms Unicode valides, y compris les caractères supplémentaires, sont préservés.

Les jonctions, liens symboliques et autres points de réanalyse sont affichés mais ignorés, y compris lorsqu’il s’agit de fichiers. Leur taille est nulle et ils n’augmentent pas les compteurs de fichiers ou dossiers. Cela évite les cycles et le parcours d’un autre volume ou d’un fichier disponible dans le cloud. Un point de réanalyse ne peut pas servir de racine d’analyse.

## Exporter {#export}

L’export CSV contient chaque entrée conservée avec son chemin, sa taille logique, ses compteurs, ses indicateurs de lien ou d’accès et l’état de l’analyse. Le JSON contient le résumé, les enfants de la racine, les plus gros fichiers, les extensions et les erreurs. Les listes d’enfants, de gros fichiers et d’extensions sont limitées par défaut à 100 entrées chacune ; les détails de 2 000 erreurs au maximum sont inclus.

Les chemins CSV sont entourés de guillemets, l’Unicode est préservé en UTF-8 avec BOM et les cellules ressemblant à des formules sont protégées. Les exports conservent les informations indiquant une analyse partielle. L’export devient disponible à la fin ou à l’arrêt de l’analyse.

Les filtres de noms et de types de l’explorateur ne restreignent pas les entrées exportées. Pour un exemple guidé, consultez [Conserver un rapport](doc:quickstart#report). Si la progression ou les totaux surprennent, utilisez le [dépannage](doc:troubleshooting#partial).
