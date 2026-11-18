---
id: automation
title: MCP, CLI et Python
description: Lancez des analyses natives depuis un script ou un assistant avec CyToolsCore.
section: Intégration
order: 3
sourceRevision: 5
---

## Poser une question sur un fichier ou dossier {#assistant}

Choisissez **Demander à l’IA** dans le menu contextuel d’une ligne ou d’un rectangle de la carte. Une fenêtre native séparée conserve le chemin exact, le type, la taille logique, les compteurs, les dates et l’état de l’analyse. Pour un dossier, elle inclut un échantillon de 12 noms d’enfants et de leurs tailles au maximum. Elle peut inclure jusqu’à 32 éléments supplémentaires de la sélection dans une limite de taille de métadonnées ; le nombre transmis est visible dans **Contexte transmis**. CyDSize ne lit pas le contenu des fichiers.

CyDSize reprend les adaptateurs de fournisseurs de **CyTools AIChat**. À l’ouverture, il détecte les clients Codex, Claude Code, Antigravity et OpenCode, leurs connexions existantes, les services locaux Ollama/LM Studio et les clés API déjà exportées dans l’environnement. La détection tourne en arrière-plan et n’envoie aucune question. Un fournisseur prêt est sélectionné visiblement au premier usage ; vos choix ultérieurs de fournisseur et de modèle sont mémorisés. Si aucun fournisseur n’est prêt, **MCP / SDK** affiche leur liste en conservant le contexte de l’élément. **Détecter à nouveau** actualise les états et les véritables catalogues de modèles.

Choisissez **Fournisseur** et **Modèle**, saisissez la question puis cliquez sur **Envoyer via CyToolsCore**. Codex utilise le modèle par défaut annoncé par son catalogue au lieu de supposer un nom. Un client natif réutilise son compte existant sans clé API. Les fournisseurs API demandent leur propre clé ; leurs adresses standard sont intégrées. Une clé peut être ajoutée dans le champ masqué du fournisseur API sélectionné. **Aide du fournisseur** ouvre le guide officiel d’installation ou de connexion. Seuls les fournisseurs installés ou configurés peuvent répondre ; la présence du client ne prouve pas à elle seule l’accès au modèle. Un échec reste une erreur, sans réessai automatique chez un autre fournisseur.

CyToolsCore fonctionne localement dans le compagnon de l’application et gère la session, la tâche, l’annulation et le nettoyage. Aucun serveur Core, URL, jeton client, identifiant d’opération ou champ de demande n’est à configurer. Le compagnon et son Python privé sont fournis dans le portable. Les questions restent indépendantes de l’explorateur de disque ; **Annuler la demande** annule la tâche Core, et fermer la fenêtre ferme son arbre de processus. La question et les métadonnées sont transmises au fournisseur choisi selon son compte et ses conditions. CyDSize lui-même ne lit pas le contenu des fichiers pour cette fonction.

Les choix sans secret sont mémorisés dans `data/assistant-providers.json`. Les clés API proviennent de l’environnement existant ou du Gestionnaire d’identifiants Windows ; les nouvelles clés ne sont jamais placées dans les paramètres Core, les lignes de commande ou les préférences exportées. Les comptes CLI restent gérés par leur propre client. Cette intégration couvre les quatre clients agents, Ollama, un serveur local compatible OpenAI comme LM Studio, OpenAI API, Claude API et OpenRouter. Les fonctions complètes d’AIChat, dont ses moteurs GGUF et vocaux gérés, ne font pas partie de cette intégration.

## Ligne de commande native {#cli}

Exécutez ces commandes depuis le dossier de l’application portable. Remplacez le dossier d’exemple par votre cible réelle. Entourez de guillemets les chemins contenant des espaces.

```powershell
.\cydsize-cli.exe drives
.\cydsize-cli.exe scan "D:\Projets" --threads 2 --limit 100 --json rapport.json --csv rapport.csv
```

La CLI écrit le résumé JSON sur stdout. `--progress` écrit la progression en JSON sur stderr. `--max-nodes` fixe le nombre maximal d’entrées conservées. Les codes de sortie sont 0 pour une analyse terminée, 1 pour un échec, 3 pour une limite d’éléments atteinte et 130 pour une annulation. Les erreurs d’accès à des sous-dossiers sont indiquées par `partial` et `errorCount`, même si le code de sortie vaut 0.

## SDK Python {#python}

La distribution portable comprend un environnement Python privé, le SDK et CyToolsCore. Indiquez explicitement l’exécutable natif lorsque vous utilisez une autre installation Python. Le SDK seul ne dépend d’aucune bibliothèque tierce.

```python
from cydsize import Client

client = Client(executable=r"D:\Apps\CyDSize\cydsize-cli.exe")
print(client.drives())
result = client.scan(r"D:\Projets", threads=2, limit=20,
                     json_output="rapport.json", csv_output="rapport.csv")
print(result["totalBytes"], result["partial"])
```

`Client.scan` accepte aussi `max_nodes` et une fonction `check_cancelled`. Lever une exception dans cette fonction arrête le processus natif et attend sa fin avant de propager l’exception. Les erreurs au lancement lèvent `ScanError`, `ValueError` ou `OSError`.

## Configuration MCP {#mcp}

Ouvrez **MCP / SDK** dans l’application et copiez la configuration produite dans votre client MCP. Elle désigne le Python privé, `app/tool.py` et un dossier de données dédié. La distribution comprend aussi `mcp-config.json` avec les chemins de son emplacement courant. Régénérez cette configuration après déplacement du dossier.

CyToolsCore expose `op_list_drives` et `op_scan_directory`. Les opérations démarrent des tâches asynchrones. Consultez `cy_get_job` avec le `jobId` reçu ou annulez avec `cy_cancel_job`. Pour analyser un dossier, utilisez cette enveloppe de paramètres :

```json
{"parameters":{"path":"D:\\Projets","threads":2,"limit":100}}
```

Si vous omettez `maxNodes`, le MCP adapte la limite au budget de mémoire du runtime, jusqu’à 80 millions d’entrées. Le champ `maxNodes` du résumé indique la limite appliquée. Une limite explicite qui dépasse le budget est refusée avant le démarrage.

La cible est inspectée sur place : elle n’est pas copiée dans le stockage des tâches. Le compte exécutant le runtime doit déjà être autorisé à lire les dossiers visés. Les rapports sont créés dans le dossier de sortie privé de la tâche.

Le résultat contient le même résumé que la CLI native, ainsi que les chemins des rapports JSON et CSV de l’arborescence complète. Les tâches MCP sont temporaires. Conservez les résultats souhaités avec `cy_export_job` avant d’appeler `cy_finish_task` ou de fermer la session MCP. Les schémas et le cycle de vie des tâches proviennent du véritable runtime CyToolsCore utilisé par CyDoc Studio.

Consultez l’[API C++](doc:cpp-sdk) pour intégrer directement le moteur dans une autre application native.
