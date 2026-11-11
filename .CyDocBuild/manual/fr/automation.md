---
id: automation
title: MCP, CLI et Python
description: Lancez des analyses natives depuis un script ou un assistant avec CyToolsCore.
section: Intégration
order: 3
sourceRevision: 2
---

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
{"parameters":{"path":"D:\\Projets","threads":2,"maxNodes":80000000,"limit":100}}
```

La cible est inspectée sur place : elle n’est pas copiée dans le stockage des tâches. Le compte exécutant le runtime doit déjà être autorisé à lire les dossiers visés. Les rapports sont créés dans le dossier de sortie privé de la tâche.

Le résultat contient le même résumé que la CLI native, ainsi que les chemins des rapports JSON et CSV de l’arborescence complète. Les tâches MCP sont temporaires. Conservez les résultats souhaités avec `cy_export_job` avant d’appeler `cy_finish_task` ou de fermer la session MCP. Les schémas et le cycle de vie des tâches proviennent du véritable runtime CyToolsCore utilisé par CyDoc Studio.

Consultez l’[API C++](doc:cpp-sdk) pour intégrer directement le moteur dans une autre application native.
