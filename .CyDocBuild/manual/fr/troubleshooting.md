---
id: troubleshooting
title: Résoudre un problème
description: Diagnostiquer le démarrage, les analyses partielles, les tailles, la corbeille et l’aide hors ligne.
section: Aide
order: 6
previous: recycle-bin
next:
sourceRevision: 4
---

Choisissez le symptôme observé, suivez la vérification et confirmez le résultat attendu. Pour une première analyse, utilisez le [tutoriel guidé](doc:quickstart).

## L’application ne démarre pas ou l’accès est refusé {#startup}

Lancez **CyDSize.exe** depuis son dossier extrait ou installé complet et acceptez l’élévation Windows. Refuser la demande UAC empêche le démarrage de l’interface graphique. La CLI et le MCP héritent des droits de leur processus hôte.

Si seuls certains dossiers échouent, ouvrez **Erreurs d’analyse** depuis le compteur de la barre d’état. Les droits administrateur ne rendent pas tous les dossiers système lisibles. Choisissez un dossier accessible ; ne modifiez pas les autorisations système simplement pour terminer une analyse.

**Résultat attendu :** la fenêtre s’ouvre et le dossier accessible est analysé. Les erreurs restantes indiquent les données omises ; consultez [Dossiers protégés et liens](doc:scanning#access).

## L’analyse est partielle, lente ou atteint sa limite {#partial}

| Ce que vous voyez | Vérification et action | Résultat attendu |
| --- | --- | --- |
| Progression sans pourcentage | Le nombre de dossiers reste inconnu jusqu’à la fin du parcours. Suivez les compteurs et le chemin courant. Essayez un dossier plus petit pour comparer. | Les compteurs avancent ; un état final apparaît en fin de parcours. |
| Analyse annulée / arrêtée | **Arrêter** conserve les entrées découvertes. Utilisez **F5** pour un nouveau parcours complet. | La nouvelle analyse remplace le résultat partiel. |
| Limite atteinte | La limite d’entrées borne la mémoire utilisée. Analysez d’abord un dossier plus petit ; augmentez la limite dans les options seulement si la mémoire disponible le permet. | L’analyse réduite termine sans atteindre la limite. |
| Analyse terminée avec erreurs | Consultez **Erreurs d’analyse** : certaines entrées étaient inaccessibles, ont disparu ou portaient un nom invalide. | Vous identifiez la cause du total partiel, même après la fin de l’analyse. |

L’export est disponible après la fin ou l’arrêt et conserve l’état partiel. Consultez les [paramètres d’analyse](doc:scanning#stop) avant de changer le parallélisme.

**Récupérer mes droits…** est disponible au clic droit sur un élément de l’explorateur, dans **Erreurs d’analyse** pour un accès refusé et dans les détails de la tâche en échec. Si le message Windows identifie précisément le sous-dossier bloqué, CyDSize le présente directement.

Vérifiez le compte Windows et les chemins listés. **Accorder le droit Modifier** ajoute à ce compte les droits de lecture, d’écriture et de suppression sur les seuls éléments affichés. Les autres autorisations et le propriétaire sont conservés. Les liens, les racines de disque et les dossiers système protégés sont exclus. Un refus explicite peut empêcher la réparation. Actualisez l’analyse avec **F5**. Aucune suppression ne démarre et aucune tâche en échec ne reprend sans action de votre part.

## Les totaux ou pourcentages semblent incorrects {#sizes}

1. Choisissez **Réinitialiser les filtres** et vérifiez le dossier courant ainsi que la **Base des pourcentages** au-dessus de la liste.
2. Utilisez **Vue dossier** pour comparer les enfants immédiats. Les parents de l’arborescence incluent déjà leurs descendants ; additionner toutes les lignes les compte deux fois.
3. Après une mise à la corbeille, une restauration ou une modification externe, appuyez sur **F5** pour actualiser l’analyse. Redémarrez CyDSize pour actualiser les indicateurs de capacité Windows dans la barre latérale.

**Résultat attendu :** les tailles et les parts utilisent le dossier et le dénominateur voulus. Un écart persistant avec l’espace utilisé de Windows peut venir de l’allocation, de la compression, des liens physiques, des liens ignorés ou des erreurs d’accès. Consultez l’[exemple chiffré](doc:sizes#map) et la [capacité des lecteurs](doc:sizes#capacity).

## Une tâche de corbeille ou de restauration n’aboutit pas {#recycling}

Ouvrez **Tâches et corbeille**, sélectionnez la tâche et lisez son résultat avant de réessayer.

| Symptôme | Vérification et solution | Résultat attendu |
| --- | --- | --- |
| En attente / en pause | La corbeille attend dix secondes ; les tâches rouvertes démarrent en pause. Examinez-les et choisissez **Reprendre la file** lorsque vous êtes prêt. | Chaque fenêtre traite ses tâches une par une. |
| Dossier impossible à recycler sous filtre | Effacez les filtres de noms et de types avant de sélectionner un dossier. Sous filtre, la corbeille porte sur les fichiers. | L’action sur le dossier devient disponible pour une cible locale prise en charge. |
| Élément modifié ou remplacé | Relancez l’analyse et examinez l’élément actuel avant une nouvelle demande. | La demande utilise l’identité courante plutôt que des métadonnées périmées. |
| Destination de restauration existante | Déplacez ou renommez la destination concurrente, puis réessayez la restauration. | L’élément est restauré sans écraser les données existantes. |
| Élément recyclé indisponible | Vérifiez la corbeille Windows. CyDSize ne peut pas restaurer les données qui en ont été retirées. | Vous savez si la récupération reste possible. |
| Autre fenêtre | Utilisez la fenêtre qui a lancé la tâche pour la suspendre ou l’annuler. | Les autres fenêtres peuvent continuer à traiter leurs propres tâches. |
| Refus de Windows sans code | Dans **À traiter**, essayez **Forcer la corbeille…** pour conserver une possibilité de restauration. | La corbeille CyDSize utilise encore de l’espace sur le disque. |
| Suppression définitive souhaitée | Sélectionnez l’élément puis **Forcer la suppression…**. Vérifiez les chemins et confirmez. | Seuls les éléments supprimés avec succès quittent le disque. Contrôlez les erreurs partielles. |
| Élément trop volumineux | Ouvrez **Propriétés de la corbeille** et vérifiez la capacité du lecteur. Augmentez la limite ou sélectionnez de plus petits groupes. | Pour vérifier la réussite, cherchez **Dans la corbeille** dans l’historique. |
| Chemin trop long | Raccourcissez un nom de dossier parent, puis relancez l’analyse avec **F5**. | Vous pouvez sélectionner l’élément à son nouveau chemin. |
| Historique inaccessible en écriture | Une ancienne version de CyDSize peut verrouiller le dossier. Vérifiez que `data/` est accessible en écriture et que le stockage dispose d’espace libre. Conservez l’historique, puis redémarrez CyDSize après avoir corrigé la cause. | La page des tâches ne signale plus d’erreur de stockage avant de nouvelles demandes. |

Après une interruption au résultat incertain, examinez le chemin d’origine et la corbeille Windows avant de réessayer. Consultez [Conservation et cibles prises en charge](doc:recycle-bin#storage).

## L’assistant ou le client MCP ne se connecte pas {#connection}

Pour l’assistant intégré, vérifiez le fournisseur et le modèle choisis, puis utilisez **Se connecter / Nouvelle conversation**. La détection seule ne prouve pas que l’accès fonctionne ; les appels d’outils exigent un modèle compatible.

Pour la fenêtre ouverte, vérifiez que **Démarrer le MCP de la fenêtre** est actif, recopiez son adresse et sa configuration courantes et utilisez un client Streamable HTTP. Les profils avec jeton en génèrent un nouveau à chaque démarrage. Pour les analyses indépendantes, utilisez la configuration stdio distincte ou le service autonome protégé par jeton.

**Résultat attendu :** le client lit l’état du service voulu. Une demande contrôlée en attente de confirmation locale est connectée, mais pas encore approuvée. Consultez [Choisir une intégration](doc:automation#choose) pour distinguer les services.

## F1, une page ou une illustration ne s’ouvre pas {#manual}

Ouvrez directement **Documentation/Documentation.html** depuis le dossier de l’application. Conservez tout le dossier **DocData/** à côté. Extrayez d’abord l’archive complète ; l’affichage des sources sur GitHub ne peut pas exécuter le manuel. Copier le seul fichier HTML ne suffit pas.

**Résultat attendu :** la navigation et le texte apparaissent sans serveur ni accès Internet. Si seul un sujet manque, revenez à l’accueil ou recherchez-le avec **Ctrl+K**. Le sélecteur de langue conserve le sujet et la section en anglais ou en français. **Échap** ferme une illustration agrandie ; un graphe défile avec la page tant que vous ne choisissez pas **Explorer le graphe**.

Si F1 échoue encore, indiquez l’entrée d’aide utilisée, le titre de la page, la version de CyDSize et l’erreur exacte dans votre signalement au [suivi des problèmes](https://github.com/MrMybal/CyDSize/issues). Vérifiez les chemins, noms de fichiers et captures avant de partager des informations privées.
