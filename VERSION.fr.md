# CyDSize 0.2.13

[English](VERSION.md) · **EN DÉVELOPPEMENT**

## Version actuelle

Application native Windows x64, SDK C++/Python, CLI et intégration MCP locale.
La [release 0.2.13](https://github.com/MrMybal/CyDSize/releases/tag/v0.2.13) fournit un setup hors ligne Windows x64 et un portable géré complet. Les fichiers de release et les métadonnées de mise à jour sont disponibles dans le dépôt de distribution public.

## Changements de la version 0.2.13

- Analysez plusieurs disques dans des fenêtres distinctes. Chaque fenêtre dispose de sa propre file et partage l’historique des tâches.
- Retrouvez les échecs après redémarrage, filtrez-les par cause et réessayez depuis la liste ou le menu contextuel. Les erreurs Windows indiquent le chemin bloqué lorsqu’il est connu.
- Forcez la mise à la corbeille avec une solution de récupération sur le même disque ou confirmez une suppression définitive directement depuis la sélection. La suppression prend en charge les chemins longs et les fichiers en lecture seule.
- Récupérez le droit Modifier pour le compte Windows courant après vérification des chemins concernés. Le propriétaire est conservé et les tâches en échec ne sont pas relancées automatiquement.

## Changements précédents

- CyMCPSDK 0.8.0, Code Mode embarqué actif par défaut, catégories d’API et grep natif paginé.
- Index documentaire à la demande intégré : guide IA explicitement lisible et lien vers le manuel propre à chaque copie de l’application.
- Désactivation configurable, traces CyInsight partagées facultatives, politiques/schémas/annulations conservés et binaires compilés localement.

- Première publication du setup et du portable autonome avec CyInstaller 0.1.0, vérification GitHub explicite (HTTPS/SHA-256, sans signature de l’éditeur), moteurs par copie, données conservées, confirmation du démarrage et retour arrière.
- Les anciennes installations locales signées nécessitent une migration vers une nouvelle copie distincte ; leur politique ne peut pas revenir au mode GitHub par mise à jour ordinaire.
- CyUI 1.3.0 et CyDoc 0.2.0 ; parcours, dépannage, schémas et guide des mises à jour complets en anglais/français.

- Parcours des métadonnées accéléré avec buffers de 64 Kio réutilisés, lots de publication agrandis et moins de verrouillages de progression. Le parallélisme de l’application et de la CLI s’adapte au stockage ; les réglages manuels et le parcours compatible restent disponibles.
- Les actions de corbeille confirment les demandes, expliquent la file suspendue et affichent des erreurs lisibles par élément. Les changements de date des dossiers ne bloquent plus leur traitement ; les contrôles d’identité et des fichiers restent actifs.
- Correction de la fermeture de la page MCP/SDK après détection : les capacités conservent leur type booléen et les données de fournisseur invalides sont isolées de l’interface d’analyse.
- Icônes distinctes pour les dossiers/fichiers, texte contrasté dans les barres/cartes et couleurs de part pour tous les éléments sélectionnés.
- Base des pourcentages mémorisée : contenu filtré (par défaut), dossier complet ou analyse complète, avec dénominateur visible.
- Propriétés Windows dans les menus contextuels des éléments et avec Alt+Entrée.
- CyDSize intègre la détection native des fournisseurs, le chat en continu et l’automatisation via CyMCPSDK.
- CyMCPSDK 0.8.0 (`721df76`) annonce la fenêtre ouverte pour la découverte locale. Les versions compatibles de CyMCPHub peuvent aussi identifier les instances protégées par jeton.
- Local contrôlé est le profil MCP par défaut lorsque les préférences ne contiennent aucun choix. L’adresse suffit pour se connecter et CyDSize applique ses autorisations et confirmations. Les profils déjà choisis sont conservés.
- CyInstaller fournit un setup hors ligne Windows x64 et gère les mises à jour vérifiées en mode GitHub des copies installées et portables en conservant le dossier de données.
- Le chat et les clients MCP ou CLI connectés à la fenêtre peuvent piloter l’analyse, la navigation, les options et la corbeille. Le chat intégré et les profils MCP contrôlés utilisent les confirmations de CyDSize.
- Correction d’une erreur intermittente lors de la lecture de l’état d’une tâche en cours d’annulation depuis la CLI.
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
- La mise à la corbeille est disponible sur les disques locaux fixes. La corbeille CyDSize conserve les données sur le disque d’origine jusqu’à leur restauration ou leur suppression définitive. La restauration nécessite que les données soient encore présentes et préserve les fichiers existants.
- Les boîtes de dialogue système et diagnostics natifs suivent la langue de Windows ; les identifiants CLI/API restent en anglais.
- Demander à l’IA nécessite un client agent installé/connecté ou une API/un service local configuré. La disponibilité et les droits sur les modèles dépendent du fournisseur choisi ; une question en échec n’est jamais réessayée automatiquement chez un autre fournisseur.
- La génération réelle de bout en bout a été vérifiée avec Codex ; les autres adaptateurs sont fournis, mais leurs parcours payants ou propres aux modèles n’ont pas tous été exécutés.

## Problèmes

Aucune liste de tickets détaillée n’est encore publiée pour cette version de développement. Signalez les problèmes reproductibles dans le [suivi des problèmes](https://github.com/MrMybal/CyDSize/issues). Le [manuel](Documentation/Documentation.html#/fr/overview) décrit le comptage, la récupération et les API.
