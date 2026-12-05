---
id: automation
title: Assistant, MCP, CLI et Python
description: Pilotez la fenêtre de CyDSize ou lancez des analyses indépendantes depuis vos scripts et assistants.
section: Intégration
order: 7
previous:
next: cpp-sdk
sourceRevision: 15
---

## Choisir une intégration {#choose}

Utilisez l’assistant intégré pour travailler dans CyDSize sans configurer de client externe. Le MCP de la fenêtre permet de la piloter depuis un autre client. La CLI, le MCP autonome et le SDK Python lancent des analyses indépendantes avec rapports conservés. Ces tâches ne modifient pas l’analyse affichée dans la fenêtre.

| Objectif | Point d’entrée | Poursuivre avec |
| --- | --- | --- |
| Discuter de l’analyse courante | **Demander à l’IA** | [Assistant](doc:automation#assistant) |
| Piloter la fenêtre ouverte | **MCP / SDK → Démarrer le MCP de la fenêtre** | [Connexion à la fenêtre](doc:automation#desktop) |
| Lancer une analyse indépendante | `cydsize-cli.exe scan` ou stdio `mcp` | [CLI](doc:automation#cli) / [MCP](doc:automation#mcp) |
| Réutiliser les scripts Python | `Client.scan` / `Client.drives` | [SDK Python](doc:automation#python) |
| Intégrer le moteur natif | `CyDSize::Core` | [SDK C++](doc:cpp-sdk) |

```graph
{"id":"integration-map","title":"Pilotage de la fenêtre et rapports indépendants","controls":"minimal","nodes":[{"id":"client","title":"Client externe","description":"Choisissez le service de la fenêtre courante ou la CLI et le MCP autonomes pour des rapports indépendants.","x":0,"y":0,"outputs":[{"id":"desktop","label":"MCP de la fenêtre","type":"exec"},{"id":"jobs","label":"CLI / MCP autonomes","type":"exec"}],"href":"doc:automation#choose"},{"id":"window","title":"Fenêtre CyDSize ouverte","description":"Utilise l’analyse affichée, la sélection courante et les autorisations et le profil de la fenêtre.","x":340,"y":0,"inputs":[{"id":"in","label":"Actions de la fenêtre","type":"exec"}],"href":"doc:automation#desktop"},{"id":"worker","title":"Analyse indépendante","description":"Crée une tâche conservée, distincte de l’analyse affichée dans la fenêtre.","x":340,"y":210,"inputs":[{"id":"in","label":"Demande d’analyse","type":"exec"}],"outputs":[{"id":"report","label":"Résultat","type":"data"}],"href":"doc:automation#mcp"},{"id":"reports","title":"Rapports conservés","description":"Lisez les rapports JSON/CSV par identifiant de tâche et suivez les fragments de ressources pour les gros résultats.","x":680,"y":210,"inputs":[{"id":"in","label":"JSON / CSV","type":"data"}],"href":"doc:automation#mcp"}],"links":[{"from":["client","desktop"],"to":["window","in"]},{"from":["client","jobs"],"to":["worker","in"]},{"from":["worker","report"],"to":["reports","in"]}]}
```

La vue textuelle du graphe liste les rôles et leurs connexions, avec des liens directs vers la documentation. Choisissez **Explorer le graphe** pour déplacer ou zoomer ; **Échap** revient à la lecture. Pour un échec de connexion, consultez le [dépannage](doc:troubleshooting#connection).

## Utiliser l’assistant {#assistant}

Ouvrez **Demander à l’IA** dans la barre latérale. Depuis un fichier, un dossier ou la carte, la même commande ouvre le panneau avec les métadonnées de l’élément. Consultez **Contexte transmis** avant de vous connecter. Le fournisseur choisi reçoit ces données et les métadonnées renvoyées par les outils qu’il appelle. Choisissez le fournisseur et le modèle, puis cliquez sur **Se connecter / Nouvelle conversation** ou **Restaurer la conversation**. Le panneau affiche la réponse en continu et propose l’arrêt pendant la génération.

L’assistant peut lancer une analyse dans la fenêtre ouverte avec ses droits Windows, lire les métadonnées, parcourir les pages et les dossiers, sélectionner des éléments, modifier les options et gérer les tâches de corbeille. **Choisir un dossier pour les analyses indépendantes** s’applique aux analyses qui conservent leurs rapports. Codex App Server et les profils API OpenAI, Anthropic, OpenRouter, Ollama, OpenAI-compatible, LM Studio et llama.cpp reçoivent le registre d’outils partagé avec un modèle compatible. Les autres clients détectés répondent via leur propre transport.

La détection en arrière-plan repère les installations et configurations. La connexion vérifie l’accès effectif. Les clés API sont lues dans l’environnement ou le Gestionnaire d’identifiants Windows. Conservez vos préférences dans data/assistant-providers.json. Le SDK enregistre les nouvelles conversations dans data/assistant/conversations. **Limite du contexte API** ajuste les messages envoyés tout en conservant l’historique enregistré. Les clients natifs gèrent leur propre contexte.

## Contrôler la fenêtre ouverte {#desktop}

Pour un assistant externe ou un script, choisissez un profil dans **MCP / SDK → Contrôler la fenêtre ouverte**, puis cliquez sur **Démarrer le MCP de la fenêtre**. Copiez la configuration dans un client compatible avec le transport Streamable HTTP. Le service écoute sur `127.0.0.1`. **Local contrôlé** est le profil par défaut pour les nouvelles installations et les préférences sans profil enregistré. CyDSize conserve tout profil déjà choisi. Arrêtez le service avant de changer de profil.

| Profil | Connexion | Opérations |
| --- | --- | --- |
| Free | Adresse seule | Toutes les opérations enregistrées, sans confirmation |
| Local contrôlé | Adresse seule | Autorisations et confirmations de CyDSize |
| Jeton seul | Adresse et jeton | Toutes les opérations enregistrées, sans confirmation |
| Protégé | Adresse et jeton | Autorisations et confirmations de CyDSize |

Tant que **Free** est actif, tout processus de l’ordinateur peut appeler les outils exposés avec les droits de la fenêtre. Le service démarre uniquement lorsqu’il est activé. Les profils avec jeton en génèrent un nouveau à chaque démarrage et ajoutent l’en-tête Authorization à la configuration copiée. Le chat intégré conserve ses propres autorisations et fonctionne même lorsque le service est arrêté.

CyMCPHub peut détecter le service actif en sondant les ports locaux. Les versions du Hub qui prennent en charge `/.well-known/cymcp` peuvent identifier la fenêtre même si le profil exige un jeton. La réponse publique sur la boucle locale contient uniquement le nom `CyDSize`, la version du serveur MCP, le protocole `mcp`, le chemin `/mcp` et la valeur `requiresToken` du profil actif. Les connexions et les appels d’outils suivent le profil affiché dans l’application.

Dans un terminal, remplacez PORT par le numéro affiché dans CyDSize. Cet exemple utilise **Local contrôlé** pour consulter l’état de la fenêtre et ouvrir la page Plus gros fichiers.

    .\cydsize-cli.exe --connect http://127.0.0.1:PORT list-operations
    .\cydsize-cli.exe --connect http://127.0.0.1:PORT invoke desktop_state
    '{"action":"page","page":"largest"}' | Set-Content -Encoding utf8 desktop-args.json
    .\cydsize-cli.exe --connect http://127.0.0.1:PORT invoke desktop_navigate --params-file desktop-args.json

Avec **Jeton seul** ou **Protégé**, cliquez sur **Copier le jeton d’accès**, exécutez `$env:CYMCP_TOKEN = (Get-Clipboard -Raw).Trim()` avant la commande, puis effacez la variable avec `Remove-Item Env:\CYMCP_TOKEN`.

| Opération | Usage |
| --- | --- |
| desktop_state, desktop_scan | Lire l’état de la fenêtre, démarrer ou arrêter l’analyse affichée. |
| desktop_items | Lire les métadonnées des éléments, dossiers, plus gros fichiers, types et erreurs d’analyse. |
| desktop_navigate, desktop_settings | Naviguer, sélectionner et modifier les filtres, le tri, l’affichage et les options d’analyse. |
| desktop_tasks, desktop_task_action | Consulter l’historique de la corbeille, suspendre et annuler les tâches, ou demander la mise à la corbeille, la restauration, une nouvelle tentative et la reprise. |
| desktop_action | Demander un export, ouvrir les boîtes de dialogue de configuration, modifier le menu de l’Explorateur ou ouvrir les propriétés, l’Explorateur et l’aide. |
| desktop_assistant | Consulter et détecter les fournisseurs, modifier le fournisseur ou le modèle, arrêter une réponse et demander une connexion, une restauration de conversation ou une déconnexion. |
| desktop_confirmation | Consulter le résultat d’une demande après confirmation dans la fenêtre. |

Utilisez le `scanId` courant et les identifiants renvoyés par `desktop_state` et `desktop_items` pour agir sur les éléments analysés. Avec **Free** et **Jeton seul**, indiquez un `path` absolu pour parcourir un dossier, exporter ou charger et enregistrer une configuration via `desktop_action`. Avec un profil contrôlé, certains appels renvoient `awaiting_confirmation` et un `requestId` à transmettre à `desktop_confirmation`. Une demande de corbeille approuvée entre dans la file. Suivez sa progression avec `desktop_tasks`. Utilisez **Arrêter le MCP de la fenêtre** pour fermer l’accès externe.

## Ligne de commande native {#cli}

Lancez les commandes depuis le dossier portable. Utilisez des chemins absolus pour les arguments d’analyse du registre. La commande scan conserve ses options et sa sortie JSON historiques.

    .\cydsize-cli.exe --help
    .\cydsize-cli.exe drives
    .\cydsize-cli.exe scan "D:\Projets" --threads 2 --json rapport.json --csv rapport.csv
    .\cydsize-cli.exe list-operations
    .\cydsize-cli.exe describe scan_directory
    '{"path":"D:\\Projets","maxNodes":10000}' | Set-Content -Encoding utf8 args.json
    .\cydsize-cli.exe invoke scan_directory --params-file args.json

La CLI écrit le JSON sur stdout et les diagnostics sur stderr. La commande scan conserve les codes 0 (terminée), 1 (échec), 3 (limite d’entrées) et 130 (annulation). Invoke renvoie 0 pour une tâche terminée, y compris un résultat partiel, 1 pour un échec et 130 pour une annulation. Consultez summary.partial et summary.state. Utilisez --params pour du JSON en ligne ou --params-file pour éviter les difficultés de guillemets. --data-dir permet de choisir un magasin local et d’interroger un résultat par son ID depuis un autre processus. Le scanner autonome et ses tâches sont indépendants du dossier affiché dans l’explorateur de CyDSize.

## Configuration MCP {#mcp}

Copiez la configuration stdio depuis **MCP / SDK**. Elle contient le chemin actuel de `cydsize-cli.exe` et les arguments `["mcp"]`. Si vous utilisez le modèle `mcp-config.json` du portable, indiquez le chemin complet de l’exécutable dans `command`. La connexion stdio est privée et hérite des droits du compte Windows qui la lance.

Pour lancer un service séparé, définissez CYMCP_TOKEN avec un jeton aléatoire d’au moins 32 caractères, exécutez cydsize-cli.exe serve --port 8766, puis connectez le client à http://127.0.0.1:8766/mcp avec un en-tête Bearer. Un terminal peut joindre cette instance avec --connect http://127.0.0.1:8766/v1 et le même jeton. Le service HTTP écoute uniquement sur la boucle locale IPv4.

| Opération | Usage |
| --- | --- |
| list_drives, op_list_drives | Lire les métadonnées des volumes Windows. |
| scan_directory | Analyser un dossier et attendre son résultat. |
| op_scan_directory | Démarrer une tâche. Passez {"parameters":{"path":"D:\\Projets"}}. |
| cy_get_job, cy_cancel_job | Suivre la progression ou annuler via jobId. Un serveur arrêté laisse la tâche interrompue dans l’historique. |
| read_report | Lire le JSON ou CSV complet par morceaux, avec offset et nextOffset. |
| open_report_resource, read_report_resource | Ouvrir une ressource SDK privée et suivre ses fragments. MCP accepte aussi resources/read. |
| cy_export_job, cy_finish_task | Exporter vers un nouveau dossier avec --allow-export ou retirer explicitement des rapports conservés. Passez jobId pour un ancien résultat. |

Utilisez --read-only dans la CLI ou le serveur MCP pour refuser analyses, annulations, nettoyage et exports. L’accès aux dossiers exige les droits de lecture Windows. Les tâches et rapports sont enregistrés par défaut dans data/automation/jobs et restent disponibles après redémarrage. Au-delà de 256 Kio de résumé, le résultat en ligne contient les totaux et le fichier JSON intégral reste accessible. La taille maximale d’un CSV est de 4 Gio. Le plafond maxNodes s’adapte à la RAM disponible, jusqu’à 80 millions d’entrées.

Placez les options globales avant la commande. Le MCP et l’assistant intégré utilisent par défaut la recherche, la description et l’appel à la demande. --compact conserve ce réglage ; --direct-tools expose les schémas MCP complets si Code Mode et l’index documentaire sont désactivés. Le catalogue complet et la découverte CLI restent disponibles. --cache-ttl fixe le TTL de découverte pour les clients qui le prennent en charge. Les tâches en cours se suivent avec cy_get_job, tandis que les ressources SDK exposent des instantanés des rapports terminés. --spool permet aux instantanés dépassant 1 Mio d’occuper un cache disque privé de 1 Gio au maximum, avec un TTL de 30 minutes par défaut et 32 entrées au plus. --report-ttl SECONDES règle cette durée séparément. search_help utilise la recherche littérale du SDK sur cydsize://help/automation. Une référence expirée s’ouvre à nouveau à partir du rapport conservé. --metrics FICHIER journalise les noms d’opérations, durées, volumes et statuts dans un JSONL privé. Le chat ne se connecte pas aux outils d’autres applications.

## Découvrir et filtrer les API {#discovery}

Commencez par `cy_tools_search({view:"categories"})` pour obtenir les nombres de
fonctions. Utilisez `category:"desktop"`, `"volumes"`, `"scans"`, `"jobs"`,
`"reports"` ou `"documentation"` avec un `query` facultatif, puis chargez le
schéma nécessaire via `cy_tools_describe({name})`. Appelez ensuite
`cy_tools_call({name,arguments})`. Les noms `desktop.state`, `volumes.list`,
`scans.start`, `jobs.get` et `reports.read` regroupent les API. Les noms historiques
restent disponibles dans `general`.

Ajoutez `grep:{text:"error",ignore_case:true,limit:20,context_lines:1}` à
`cy_tools_call` pour filtrer son résultat dans le SDK. Poursuivez avec
`cy_resources_grep`, en conservant `resource.uri`, `nextCursor` et les mêmes options.
La commande s’exécute une fois ; aucun exécutable grep externe n’est requis.
La recherche est littérale avec repli de casse ASCII. Les résultats conservés sont
privés et expirent selon leur TTL.

La version distribuée active Code Mode par défaut et propose `cy_tools_execute({code,input})`.
Le corps JavaScript asynchrone peut enchaîner des API avec
`await tools.call(name,args)` et retourner seulement les champs utiles.
Sans Code Mode, effectuez plusieurs appels `cy_tools_call` successifs.
L’application exécute JavaScript en interne, sans Node.js ni processus auxiliaire.
Les actions terminées ne sont jamais rejouées automatiquement.

Codex app-server et les API utilisent les outils attachés. Les adaptateurs CLI
comme codex-exec, Claude Code et ACP exigent leur configuration MCP native prise
en charge, vers la fenêtre ou le serveur stdio autonome. Un attachement direct
non pris en charge ne sélectionne pas silencieusement une autre connexion.

Désactivez Code Mode avec `--no-code-mode` ou `CYDSIZE_CODE_MODE=0`.
L’index documentaire est actif par défaut, avec un guide IA embarqué et un lien
vers le manuel résolu depuis l’exécutable. Aucun document n’est lu au démarrage.
Remplacez cet index avec `--documentation-index FICHIER` ou
`CYDSIZE_DOCUMENTATION_INDEX` ; désactivez-le avec `--no-documentation` ou
`CYDSIZE_DOCUMENTATION=0`. L’exemple `sdk/examples/documentation-index.json`
illustre les liens et ressources personnalisés. `cy_tools_search({view:"documentation"})` liste le guide IA et
le manuel sans les télécharger. Lisez les entrées `readable:true` avec
`cy_resources_read`. Le guide embarqué et les fichiers explicitement choisis dans la configuration
hôte sont des ressources lisibles. Les liens acceptent les formats CyDoc,
Markdown, HTML, PDF, OpenAPI et les étiquettes personnalisées.

## SDK Python et mise à jour {#python}

Client.scan et Client.drives continuent d’appeler l’exécutable natif. Le portable conserve la bibliothèque standard Python pour les scripts existants et l’ancien point d’entrée app/tool.py. Le chat et le serveur MCP s’exécutent en natif.

Pour récupérer des rapports encore présents dans une ancienne base de tâches, lancez la commande suivante depuis le portable à jour. Elle lit la base et les rapports sans modifier la source. Les tâches terminées gardent leurs identifiants, les tâches en cours deviennent interrompues et les rapports déjà nettoyés restent indisponibles.

    .\runtime\python\python.exe app/tool.py migrate-reports data/mcp

Utilisez ensuite `invoke cy_get_job` avec l’identifiant d’origine. Le lanceur de compatibilité transmet les commandes d’automatisation courantes à la CLI native. Le serveur HTTP autonome lancé avec `serve` exige `CYMCP_TOKEN`. L’accès HTTP local à l’application graphique suit le profil sélectionné pour la fenêtre. La création de clients, les sessions partagées, l’import de fichiers et la réservation de ressources de l’ancien moteur n’ont pas d’opération équivalente dans CyDSize.

Consultez l’[API C++](doc:cpp-sdk) pour intégrer directement le scanner.
