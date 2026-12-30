---
id: recycle-bin
title: Mettre à la corbeille et restaurer
description: Sélection multiple, tâches en arrière-plan, annulation et historique persistant.
section: Guides
order: 4
previous: sizes
next: troubleshooting
sourceRevision: 6
---

## Sélectionner plusieurs éléments {#selection}

Dans l’arborescence ou la liste des plus gros fichiers, **Ctrl+clic** ajoute ou retire un élément de la sélection. **Maj+clic** sélectionne une plage de lignes visibles. **Ctrl+A** sélectionne les lignes de l’arborescence actuellement affichée ou la liste des gros fichiers. Le compteur apparaît au-dessus des résultats ; **Désélectionner** remet la sélection à zéro.

Choisissez **Actions → Mettre la sélection à la corbeille**, utilisez le menu du clic droit ou appuyez sur **Suppr**. **Désélectionner** se trouve aussi dans **Actions**. La mise à la corbeille ne remplace jamais la commande d’analyse de la barre du haut. Si un dossier et ses enfants sont sélectionnés ensemble, le dossier est programmé une seule fois. Son contenu est inclus dans cette opération.

Le moteur d’analyse reste disponible pendant les opérations. Les tailles affichées sont un instantané de l’analyse. Lorsqu’une mise à la corbeille ou une restauration affecte la racine courante, CyDSize invite à appuyer sur **F5** pour actualiser les totaux.

Pour supprimer sans passer par la corbeille, sélectionnez les éléments et cliquez sur le bouton rouge **Forcer la suppression…** ou faites un clic droit et choisissez la même commande. Vérifiez la liste des chemins puis validez avec **Supprimer définitivement**. La file peut commencer immédiatement. Tout le contenu actuel des dossiers est concerné, y compris les fichiers en lecture seule. Les éléments supprimés ne sont pas restaurables. Une interruption peut laisser une partie du dossier sur le disque.

## Attendre, suspendre ou annuler {#queue}

```diagram
{"type":"flow","title":"De la sélection à la restauration","description":"Une demande en attente peut être annulée. Après une mise à la corbeille réussie, demandez la restauration depuis l’historique tant que Windows conserve l’élément.","nodes":[{"id":"select","label":"Examiner la sélection","x":20,"y":20,"href":"doc:recycle-bin#selection"},{"id":"wait","label":"Attendre au moins 10 secondes","x":320,"y":20},{"id":"cancel","label":"Annuler : élément intact","x":320,"y":180},{"id":"bin","label":"Corbeille Windows","x":700,"y":20},{"id":"restore","label":"Restaurer depuis l’historique","x":700,"y":180,"href":"doc:recycle-bin#restore"}],"edges":[{"from":"select","to":"wait"},{"from":"wait","to":"bin","label":"Réussite"},{"from":"wait","to":"cancel","label":"Avant exécution"},{"from":"bin","to":"restore","label":"Élément conservé"}]}
```

Une mise à la corbeille classique attend **10 secondes** avant de pouvoir démarrer. Les tâches sont ensuite exécutées une par une dans un thread dédié. L’interface n’attend ni l’opération Windows ni les écritures de l’historique sur le disque.

Les éléments de l’arborescence et de la liste des gros fichiers affichent **En attente de suppression** ou l’état courant de leur tâche. Les descendants d’un dossier en attente héritent de son marquage. Une bande d’avertissement apparaît également sur la carte de l’espace.

Faites un clic droit sur un élément marqué puis choisissez **Annuler les tâches en attente**, ou utilisez le menu **Actions** au-dessus de la liste. Cette action est aussi disponible dans **Tâches et corbeille → À traiter**. Annuler une tâche en attente laisse l’élément intact. L’annulation d’une tâche déjà en cours reste une demande : si Windows a déjà recyclé l’élément, utilisez sa restauration.

**Suspendre la file** empêche le démarrage de la tâche suivante sans interrompre celle en cours. La fermeture conserve les tâches en attente. Au prochain lancement, elles sont rouvertes **en pause** pour vous permettre de les examiner avant de choisir **Reprendre la file**.

## Restaurer depuis l’historique {#restore}

Ouvrez **Tâches et corbeille → Historique de la corbeille**. Chaque élément conserve son chemin d’origine, ses dates, son état et ses éventuelles erreurs. Cochez plusieurs lignes puis choisissez **Restaurer la sélection**, ou faites un clic droit sur une ligne et choisissez **Restaurer**.

La restauration utilise la même file d’arrière-plan. Les dossiers parents d’origine manquants sont recréés. Si la destination existe déjà, la restauration échoue avec un conflit en conservant l’élément dans la corbeille ; déplacez ou renommez le fichier concurrent avant de réessayer. Un conflit de dernière seconde est traité avec un nom distinct au lieu d’écraser des données ; le chemin réellement restauré est enregistré.

L’historique reste disponible après restauration et après redémarrage. Il recense les éléments traités par cette installation de CyDSize, pas l’intégralité de la corbeille Windows. Windows peut retirer les données lorsque la corbeille est vidée ou gérée par une autre application. CyDSize ne peut alors plus les restaurer ; la tentative marque l’élément indisponible lorsque son identité enregistrée n’est plus retrouvée.

La page des tâches affiche uniquement les commandes contextuelles applicables, confirme les demandes acceptées et signale une restauration suspendue. Sélectionnez une ligne pour lire le résultat et ses détails techniques repliables. Un changement de date d’un dossier ne bloque plus sa mise à la corbeille ; son identité en attente reste vérifiée. Les fichiers modifiés et les éléments remplacés restent protégés.

Les échecs restent dans **À traiter** après redémarrage. Filtrez les lignes par cause, puis sélectionnez la ligne ou faites un clic droit. Si Windows ne donne aucune raison, **Refus de Windows** ne permet pas de conclure à un dépassement de capacité.

**Forcer la corbeille…** tente à nouveau la corbeille Windows. En cas de refus, CyDSize tente un déplacement récupérable sur le même disque. Les éléments marqués **Corbeille CyDSize** restent sur le disque, dans **data/trash/recovery** ou dans **.CyDSize-Recovery** à la racine d’un autre lecteur. Utilisez l’historique pour les restaurer ou les supprimer définitivement. Une action forcée interrompue nécessite une nouvelle confirmation.

Les tentatives en échec proposent **Réessayer la mise à la corbeille**, qui programme une nouvelle tentative pour l’élément actuellement présent au chemin enregistré. L’ancienne tentative reste dans l’historique.

## Conservation et cibles prises en charge {#storage}

L’historique est conservé dans **data/trash/history.jsonl** à côté de l’exécutable. Gardez ce dossier de données lorsque vous mettez l’application à jour ou la déplacez. Vous pouvez ouvrir plusieurs fenêtres de CyDSize pour travailler sur différents disques. Chacune a sa propre file. Les tâches actives d’une autre fenêtre sont marquées **Autre fenêtre**. Suspendez ou annulez-les depuis la fenêtre d’origine. Une fois la mise à la corbeille terminée, vous pouvez restaurer l’élément depuis n’importe quelle fenêtre. Si une fenêtre se ferme avec des tâches en attente, elles sont récupérées en pause. Un échec d’écriture arrête les opérations et apparaît dans la page des tâches.

Les fichiers et dossiers de disques locaux fixes sont pris en charge. Les racines de volumes, les points de réanalyse, les chemins passant par une jonction ainsi que le dossier d’historique et ses parents sont refusés. Une demande de mise à la corbeille ne déclenche jamais de suppression définitive. Un fichier modifié ou remplacé après l’enregistrement de son identité d’analyse ou de tâche est refusé.

En cas d’échec, cliquez sur **Voir la tâche** pour lire le chemin, la cause et le diagnostic Windows. Si le dossier est trop volumineux, ouvrez **Propriétés de la corbeille**, vérifiez la taille maximale pour le lecteur concerné puis réessayez, ou procédez par petits groupes. CyDSize utilise les chemins étendus et les noms courts disponibles. Si Windows refuse encore un chemin long, raccourcissez un nom de dossier parent et relancez l’analyse.

Une opération interrompue par un arrêt imprévu du processus ou du système reste inscrite pour vérification. Si le dernier résultat Windows n’a pas pu être enregistré avant l’arrêt, examinez manuellement la corbeille Windows et le chemin d’origine. Ne relancez pas aveuglément une opération incertaine.

Le [SDK C++](doc:cpp-sdk#recycle-api) expose la même file pour les intégrations natives.

Pour une tâche en pause, un conflit ou un élément indisponible, consultez le [dépannage des tâches](doc:troubleshooting#recycling).
