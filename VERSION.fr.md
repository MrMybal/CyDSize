# CyDSize 0.2.6

[English](VERSION.md) · **EN DÉVELOPPEMENT**

## Version actuelle

Application native Windows x64, SDK C++/Python, CLI et intégration MCP locale.
Aucune version précompilée n’est encore publiée sur GitHub ; le dépôt contient les sources et le manuel hors ligne généré.

## Changements

- Icônes distinctes pour les dossiers/fichiers, texte contrasté dans les barres/cartes et couleurs de part pour tous les éléments sélectionnés.
- Base des pourcentages mémorisée : contenu filtré (par défaut), dossier complet ou analyse complète, avec dénominateur visible.
- Propriétés Windows dans les menus contextuels des éléments et avec Alt+Entrée.
- Fenêtre Demander à l’IA séparée utilisant la connexion CyToolsCore enregistrée, le chemin exact et les métadonnées de l’analyse, avec tâches asynchrones et annulation. Sans connexion, la configuration MCP / SDK s’ouvre en conservant le contexte.
- Vues arborescence/dossier avec navigation au double-clic, historique et pourcentages relatifs au dossier.
- Types de fichiers recherchables avec cases à cocher, filtres combinés, accès à l’explorateur et remise à zéro.
- Entrée CyDSize get par utilisateur pour les dossiers et lecteurs Windows, avec ajout/retrait depuis les options.
- Licence de l’application et des SDK passée à GNU GPLv3 (GPL-3.0-only) ; notices des dépendances conservées.
- Monogramme Cy blanc sur les blocs bleus/vert dans l’interface, l’icône Windows et la documentation.
- Anglais au premier lancement et traductions françaises complètes des textes de l’application, y compris les erreurs des tâches, les thèmes et le titre de fenêtre.
- Grande liste compacte, commande d’analyse/arrêt fixe, carte/détails masquables et résumé sur une ligne en bas.
- Analyses de métadonnées en arrière-plan avec progression/annulation et plafond par défaut de 80 millions d’entrées conservées. L’ancien défaut de 8 millions est migré automatiquement.
- Sélection multiple et file de corbeille Windows différée/annulable, avec historique persistant et restauration en arrière-plan.
- Reprise de l’analyse Unicode : les noms mal formés sont signalés et ignorés sans interrompre le reste du parcours.
- Rapports CSV/JSON, vues des gros fichiers/types et aide hors ligne bilingue avec CyDoc.

## Limites documentées

- Windows x64 est la seule plateforme implémentée. Les droits administrateur ne contournent pas toutes les règles d’accès de Windows.
- Les tailles sont logiques. Les liens physiques sont comptés par entrée ; les points de réanalyse et fichiers disponibles dans le cloud sont ignorés. Le moteur parcourt les répertoires sans index MFT NTFS.
- Les noms UTF-16 impossibles à représenter sont exclus des résultats sélectionnables et des totaux, et signalés comme erreurs. Les refus d’accès et limites atteintes produisent des résultats partiels explicites.
- Les résultats sont un instantané de l’analyse ; appuyez sur F5 après des opérations sur les fichiers pour actualiser les tailles.
- La mise à la corbeille récupérable prend en charge les disques locaux fixes. L’historique recense les éléments traités par cette installation. La restauration nécessite que les données restent dans la corbeille Windows et n’écrase jamais une destination existante.
- Les boîtes de dialogue système et diagnostics natifs suivent la langue de Windows ; les identifiants CLI/API restent en anglais.
- Demander à l’IA nécessite un point d’accès CyToolsCore configuré exposant une opération IA et l’environnement Python fourni. Le modèle, les identifiants et les autorisations configurés côté serveur déterminent l’exécution.

## Problèmes

Aucune liste de tickets détaillée n’est encore publiée pour cette version de développement. Signalez les problèmes reproductibles dans le [suivi des problèmes](https://github.com/MrMybal/CyDSize/issues). Le [manuel](Documentation/Documentation.html#/fr/overview) décrit le comptage, la récupération et les API.
