<table width="100%">
  <tr>
    <td width="300" align="left" valign="top">
      <a href="Documentation/Documentation.html#/fr/overview">Manuel hors ligne (HTML)</a><br>
      <a href="https://github.com/MrMybal/CyDSize">Dépôt privé</a><br>
      <a href="VERSION.fr.md">Notes de version</a><br><br>
      <sub>README</sub><br>
      <a href="README.md">English</a> · <a href="README.fr.md">Français</a>
    </td>
    <td width="400" align="center" valign="middle">
      <img src="assets/branding/cydsize.png" alt="CyDSize" width="128">
    </td>
    <td width="300" align="right" valign="top">
      <p><sub>Licence de l’application</sub><br><a href="LICENSE"><strong>GPLv3</strong></a></p>
      <p><sub>Version</sub><br><a href="VERSION.fr.md"><strong>0.2.10</strong></a><br><strong>EN DÉVELOPPEMENT</strong></p>
      <p><sub>Windows x64 · C++17</sub></p>
    </td>
  </tr>
</table>

<h1 align="center">CyDSize</h1>

Un analyseur d’espace disque natif pour Windows, conçu pour repérer les fichiers et dossiers volumineux. Parcourez les résultats pendant l’analyse, programmez la mise à la corbeille des éléments inutiles et restaurez-les depuis l’historique si nécessaire.

> **EN DÉVELOPPEMENT · 0.2.10**
>
> Version de développement destinée aux essais et aux retours. Consultez les [notes de version et limites documentées](VERSION.fr.md) avant utilisation.

[![CyDSize en français, avec une grande liste de fichiers triable et un résumé d’analyse compact](assets/screenshots/explorer-fr.png)](assets/screenshots/explorer-fr.png)

## À propos de CyDSize

Choisissez un lecteur ou un dossier dans la barre du haut puis lancez l’analyse des métadonnées en arrière-plan. La liste occupe l’espace de travail et affiche les tailles, compteurs et marqueurs de tâches. Recherchez un nom, triez par taille logique ou consultez les vues des plus gros fichiers et des types de fichiers. La carte de l’espace et les détails sont masqués au départ ; leurs onglets affichent ou masquent chaque panneau.

Passez entre **Arborescence** et **Vue dossier** au-dessus de la liste. Double-cliquez sur un dossier pour y entrer, puis utilisez **Retour**, la flèche du parent ou le bouton d’accueil. **Base des pourcentages** propose le contenu filtré (par défaut), le dossier complet ou l’analyse complète, avec le dénominateur visible. Dans **Types de fichiers**, recherchez les extensions et cochez plusieurs types ; double-cliquez sur un type ou choisissez **Voir les fichiers** pour filtrer l’explorateur. **Réinitialiser les filtres** rétablit tous les types et efface la recherche de noms.

Les dossiers et fichiers utilisent des icônes distinctes. Chaque élément sélectionné reçoit l’accent de sélection dans sa barre de part ; les pourcentages apparaissent à côté du remplissage et les textes de la carte s’adaptent au fond. Le clic droit ouvre les **Propriétés Windows** (Alt+Entrée) ou **Demander à l’IA** dans une fenêtre séparée. Les questions incluent les chemins exacts et les métadonnées de l’analyse. Comme dans CyAIChat, les fournisseurs installés et leurs connexions sont détectés automatiquement ; choisissez un fournisseur/modèle puis posez la question. CyToolsCore gère la tâche localement. Si aucun fournisseur n’est prêt, **MCP / SDK** affiche leur liste en conservant le contexte. Aucune URL ni aucun jeton de serveur Core n’est requis. Cette fonction utilise le Python/Core fourni ; consultez le [guide de l’assistant](Documentation/Documentation.html#/fr/automation/assistant).

Dans **Options → Explorateur Windows**, ajoutez ou retirez **CyDSize get** du menu contextuel des dossiers et lecteurs. Cette action lance une analyse avec élévation de l’emplacement sélectionné. Sous Windows 11, elle est accessible dans **Afficher plus d’options**. Ajoutez-la de nouveau après avoir déplacé le dossier portable.

Sélectionnez plusieurs éléments avec Ctrl/Maj, puis utilisez **Actions**, le clic droit ou Suppr pour programmer leur mise à la corbeille. Chaque tâche attend dix secondes avant son traitement. Les éléments en attente restent marqués ; le clic droit permet l’annulation. **Tâches et corbeille** regroupe la file et l’historique persistant de restauration. Conservez le dossier `data/` lors des mises à jour. Une restauration nécessite que l’élément reste dans la corbeille Windows et préserve les fichiers déjà présents à destination.

L’interface utilise CyUI. L’anglais est la langue du premier lancement ; le français se choisit dans **Options → Langue** ou avec `--lang fr`. Le choix est mémorisé. Les boîtes de dialogue système et les diagnostics natifs suivent la langue de Windows. Le manuel CyDoc bilingue s’ouvre avec F1 et fonctionne hors ligne.

## Fonctionnalités

- Analyse en arrière-plan avec résultats en direct, annulation et résultats partiels explicites.
- Capacité par défaut de **80 millions de fichiers/dossiers**, avec migration de l’ancien défaut de 8 millions.
- Arborescence recherchable et triable, 200 plus gros fichiers, statistiques par extension et carte facultative.
- Vues arborescence/dossier, historique de navigation et bases de pourcentages au choix avec totaux des fichiers correspondants.
- Types de fichiers recherchables, filtres de plusieurs extensions et intégration au menu contextuel Windows.
- Sélection multiple, corbeille différée, annulation, suspension/reprise et historique récupérable.
- Rapports UTF-8, tailles logiques sur 64 bits, exports CSV/JSON et accès à l’Explorateur.
- Interface anglais/français, cinq thèmes et préférences sauvegardées.
- CLI native, SDK C++ statique, SDK Python et serveur MCP CyToolsCore sur stdio.
- Fenêtre d’assistant CyToolsCore séparée avec contexte de l’élément, demandes en arrière-plan et annulation.

<details>
<summary>Navigation par dossier et filtres par type de fichier</summary>

[![Vue dossier avec pourcentages relatifs au dossier ouvert](assets/screenshots/folder-fr.png)](assets/screenshots/folder-fr.png)

[![Recherche d’extensions et sélection de plusieurs types](assets/screenshots/types-fr.png)](assets/screenshots/types-fr.png)

[![Explorateur filtré sur les fichiers PNG et texte](assets/screenshots/filtered-fr.png)](assets/screenshots/filtered-fr.png)

</details>

---

## Installation

L’application est implémentée pour **Windows x64** et exige les **droits administrateur**. Windows demande l’élévation au lancement ; si elle est refusée, l’interface ne démarre pas. La CLI et le MCP héritent des droits du processus qui les lance.

Aucun téléchargement précompilé n’est encore publié dans ce dépôt. Compilez les sources avec les étapes ci-dessous. Si vous disposez déjà d’une version portable, conservez son dossier complet et ouvrez `CyDSize.exe` ; `Launch-French.cmd` choisit explicitement le français. L’interface et la CLI fonctionnent sans Python installé. Le MCP portable utilise son Python privé fourni.

Pour l’aide, ouvrez [Documentation/Documentation.html](Documentation/Documentation.html#/fr/overview) depuis le dossier local des sources ou de compilation, avec son dossier `DocData/`, ou appuyez sur F1 dans l’application. L’affichage des sources sur GitHub n’exécute pas le manuel HTML.

## Sources, compilation et bibliothèques nécessaires

<details>
<summary>Compiler l’application et son environnement d’automatisation facultatif</summary>

Prérequis : Windows x64, Git, outils C++ Visual Studio 2022 avec CMake et Python 3.11+. Node.js 22+ est nécessaire uniquement pour régénérer le manuel. L’accès au dépôt privé des sources est requis.

```powershell
git clone https://github.com/MrMybal/CyDSize.git
cd CyDSize
python tools/bootstrap.py
python tools/build.py
.\build\native\bin\Release\CyDSize.exe
```

`bootstrap.py` récupère les révisions exactes de `dependencies.lock.json`. La compilation native utilise CyUI/Dear ImGui, nlohmann/json, Direct3D 11 et les API Shell de Windows. Le manuel généré est inclus et copié près de l’exécutable. Pour le régénérer :

```powershell
.\tools\build-docs.ps1
```

Pour développer le SDK Python et le MCP facultatifs :

```powershell
python -m venv runtime/python
.\runtime\python\Scripts\python.exe -m pip install -e "./external/CyToolsCore[mcp]"
.\runtime\python\Scripts\python.exe -m unittest discover -s tests -p test_integration.py -v
```

Le [manuel d’automatisation](Documentation/Documentation.html#/fr/automation) décrit la CLI, le SDK Python et la configuration MCP. Le [manuel du SDK C++](Documentation/Documentation.html#/fr/cpp-sdk) décrit l’édition de liens et les API d’analyse/corbeille. `tools/package.py` assemble le dossier portable et installe le SDK C++ ; son code indique l’archive Python embarquée officielle et l’empreinte requise. La page **MCP / SDK** de l’application génère une configuration adaptée à son emplacement courant.

</details>

---

## Licence

CyDSize est distribué sous la [licence publique générale GNU version 3](LICENSE) (`GPL-3.0-only`). Les composants tiers conservent leurs propres conditions.

### Bibliothèques tierces

| Bibliothèque · sources | Licence · texte | Utilisation / périmètre |
| --- | --- | --- |
| [CyUI](https://github.com/MrMybal/CyUI) | [MIT](licenses/CyUI-MIT.txt) | Interface graphique native ; seul le module de base est compilé. |
| [Dear ImGui](https://github.com/ocornut/imgui) | [MIT](licenses/ImGui-MIT.txt) | Interface immédiate et adaptateurs Win32/Direct3D, via la révision CyUI verrouillée. |
| [CyDoc](https://github.com/MrMybal/CyDoc) | [MIT](licenses/CyDoc-MIT.txt) | Génération du manuel et lecteur hors ligne fourni. Les outils Node servent à la compilation. |
| [CyToolsCore](https://github.com/MrMybal/CyToolsCore) | [MIT](licenses/CyToolsCore-MIT.txt) | Automatisation locale et environnement MCP facultatifs. |
| [Adaptateurs CyTools AIChat](https://github.com/MrMybal/CyTools_AIChat) | [GPL-3.0-only](licenses/CyTools-AIChat-GPL-3.0.txt) | Adaptateurs CLI/HTTP et connecteurs fournis, figés et référencés dans `app/assistant_vendor/SOURCE.json`. |
| [nlohmann/json](https://github.com/nlohmann/json) | [MIT](licenses/nlohmann-json-MIT.txt) | Rapports JSON natifs, préférences et historique. |
| [JetBrains Mono](https://github.com/JetBrains/JetBrainsMono) | [SIL OFL 1.1](licenses/JetBrainsMono-OFL.txt) | Police monospace intégrée à l’interface native via CyUI. |
| [HTTPX](https://github.com/encode/httpx) | [BSD-3-Clause](licenses/HTTPX-BSD-3-Clause.txt) | Requêtes des fournisseurs HTTP dans le compagnon IA facultatif. |
| [CPython](https://www.python.org/) | [PSF et notices des composants](https://docs.python.org/3.11/license.html) | Environnement portable privé pour l’intégration Python/MCP facultative. |
| [MCP Python SDK](https://github.com/modelcontextprotocol/python-sdk) | [MIT](https://github.com/modelcontextprotocol/python-sdk/blob/v1.30.0/LICENSE) | Transport MCP facultatif via CyToolsCore. |

Ce tableau est un index. Conservez les [notices tierces complètes](licenses/THIRD_PARTY.md), celles du lecteur dans `Documentation/DocData/` et les métadonnées de licences des dépendances Python des versions portables. Les révisions exactes des sources figurent dans [dependencies.lock.json](dependencies.lock.json).

## Références et liens

- [Manuel français](Documentation/Documentation.html#/fr/overview) · [English manual](Documentation/Documentation.html#/en/overview).
- [Dépôt privé des sources](https://github.com/MrMybal/CyDSize) · [Suivi des problèmes](https://github.com/MrMybal/CyDSize/issues).
- [Notes de version](VERSION.fr.md) · [CyUI](https://github.com/MrMybal/CyUI) · [CyDoc](https://github.com/MrMybal/CyDoc) · [CyToolsCore](https://github.com/MrMybal/CyToolsCore).
