CyMCPSDK 0.8.0 : catégories d’API à la demande, grep natif paginé, Code Mode embarqué et index documentaire facultatifs. Voir la [configuration et les exemples](sdk/examples/CyMCPSDK-0.8.md).

<table width="100%">
  <tr>
    <td width="300" align="left" valign="top">
      <a href="Documentation/Documentation.html#/fr/overview">Manuel hors ligne (HTML)</a><br>
      <a href="https://github.com/MrMybal/CyDSize">Dépôt des sources</a><br>
      <a href="VERSION.fr.md">Notes de version</a><br><br>
      <sub>README</sub><br>
      <a href="README.md">English</a> · <a href="README.fr.md">Français</a>
    </td>
    <td width="400" align="center" valign="middle">
      <img src="assets/branding/cydsize.png" alt="CyDSize" width="128">
    </td>
    <td width="300" align="right" valign="top">
      <p><sub>Licence de l’application</sub><br><a href="LICENSE"><strong>GPLv3</strong></a></p>
      <p><sub>Version</sub><br><a href="VERSION.fr.md"><strong>0.2.13</strong></a><br><strong>EN DÉVELOPPEMENT</strong></p>
      <p><sub>Windows x64 · C++17</sub></p>
      <p><a href="https://github.com/MrMybal/CyDSize/releases/download/v0.2.13/CyDSize-0.2.13-win-x64-setup.exe">Setup hors ligne</a><br><a href="https://github.com/MrMybal/CyDSize/releases/download/v0.2.13/CyDSize-0.2.13-win-x64-portable.zip">Portable complet</a></p>
    </td>
  </tr>
</table>

<h1 align="center">CyDSize</h1>

Un analyseur d’espace disque natif pour Windows, conçu pour repérer les fichiers et dossiers volumineux. Parcourez les résultats pendant l’analyse, programmez la mise à la corbeille des éléments inutiles et restaurez-les depuis l’historique si nécessaire.

> **EN DÉVELOPPEMENT · 0.2.13**
>
> Version de développement destinée aux essais et aux retours. Consultez les [notes de version et limites documentées](VERSION.fr.md) avant utilisation.

[![CyDSize en français, avec une grande liste de fichiers triable et un résumé d’analyse compact](assets/screenshots/explorer-fr.png)](assets/screenshots/explorer-fr.png)

## Premiers pas

Ouvrez `CyDSize.exe`, acceptez l’élévation Windows puis appuyez sur **Ctrl+O** pour analyser un dossier. Parcourez les résultats en direct et ouvrez **Plus gros fichiers** pour repérer les éléments volumineux. Le [tutoriel de première analyse](Documentation/Documentation.html#/fr/quickstart) explique le filtrage et l’enregistrement d’un rapport, avec les résultats attendus à chaque étape.

- [Comprendre les tailles et les pourcentages](Documentation/Documentation.html#/fr/sizes/map).
- [Recycler, annuler et restaurer](Documentation/Documentation.html#/fr/recycle-bin).
- [Résoudre un problème de démarrage, d’analyse ou de connexion](Documentation/Documentation.html#/fr/troubleshooting).
- [Choisir une intégration assistant, CLI, MCP ou SDK](Documentation/Documentation.html#/fr/automation/choose).

## À propos de CyDSize

Choisissez un lecteur ou un dossier dans la barre du haut puis lancez l’analyse des métadonnées en arrière-plan. La liste occupe l’espace de travail et affiche les tailles, compteurs et marqueurs de tâches. Recherchez un nom, triez par taille logique ou consultez les vues des plus gros fichiers et des types de fichiers. La carte de l’espace et les détails sont masqués au départ ; leurs onglets affichent ou masquent chaque panneau.

Passez entre **Arborescence** et **Vue dossier** au-dessus de la liste. Double-cliquez sur un dossier pour y entrer, puis utilisez **Retour**, la flèche du parent ou le bouton d’accueil. **Base des pourcentages** propose le contenu filtré (par défaut), le dossier complet ou l’analyse complète, avec le dénominateur visible. Dans **Types de fichiers**, recherchez les extensions et cochez plusieurs types ; double-cliquez sur un type ou choisissez **Voir les fichiers** pour filtrer l’explorateur. **Réinitialiser les filtres** rétablit tous les types et efface la recherche de noms.

La barre latérale et les menus contextuels ouvrent **Demander à l’IA** dans CyDSize. Avec un modèle compatible avec les appels d’outils, l’assistant peut lancer des analyses, consulter les métadonnées, modifier les filtres et les options, et gérer la file de corbeille. Vous confirmez la mise à la corbeille, la restauration et les exports dans CyDSize. Consultez le [guide de l’assistant](Documentation/Documentation.html#/fr/automation/assistant).

Pour connecter un assistant externe ou la CLI à la fenêtre ouverte, utilisez **MCP / SDK → Démarrer le MCP de la fenêtre**. Le profil par défaut **Local contrôlé** accepte la connexion à l’adresse de boucle locale affichée et applique les autorisations et confirmations de CyDSize. **Free**, **Jeton seul** et **Protégé** restent disponibles. Pour les analyses indépendantes et leurs rapports, utilisez `cydsize-cli.exe mcp` ou copiez la configuration stdio depuis **MCP / SDK**. Consultez [Contrôler la fenêtre ouverte](Documentation/Documentation.html#/fr/automation/desktop).

CyMCPHub peut détecter le service MCP actif. Les versions du Hub qui prennent en charge `/.well-known/cymcp` peuvent aussi l’identifier avec les profils qui exigent un jeton.

Dans **Options → Explorateur Windows**, ajoutez ou retirez **CyDSize get** du menu contextuel des dossiers et lecteurs. Cette action lance une analyse avec élévation de l’emplacement sélectionné. Sous Windows 11, elle est accessible dans **Afficher plus d’options**. Ajoutez-la de nouveau après avoir déplacé le dossier portable.

Ouvrez plusieurs fenêtres pour analyser différents disques. Sélectionnez les éléments avec Ctrl/Maj puis utilisez **Actions**, le clic droit ou Suppr. Vous avez dix secondes pour annuler une mise à la corbeille classique. **Tâches et corbeille** conserve les échecs et permet de les filtrer par cause. **Récupérer mes droits** affiche les chemins concernés avant de modifier les permissions.

**Forcer la corbeille** réessaie la corbeille Windows et peut utiliser la corbeille CyDSize sur le même disque. Les éléments restent récupérables et occupent toujours de l’espace. **Forcer la suppression** demande une confirmation et entraîne une suppression irréversible. Conservez le dossier `data/` lors des mises à jour.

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
- CLI native, SDK C++ statique, SDK Python et serveur CyMCPSDK sur stdio ou HTTP local.
- Chat natif avec contexte, réponses en continu, outils et annulation.

<details>
<summary>Navigation par dossier et filtres par type de fichier</summary>

[![Vue dossier avec pourcentages relatifs au dossier ouvert](assets/screenshots/folder-fr.png)](assets/screenshots/folder-fr.png)

[![Recherche d’extensions et sélection de plusieurs types](assets/screenshots/types-fr.png)](assets/screenshots/types-fr.png)

[![Explorateur filtré sur les fichiers PNG et texte](assets/screenshots/filtered-fr.png)](assets/screenshots/filtered-fr.png)

</details>

---

## Installation

L’application est implémentée pour **Windows x64** et exige les **droits administrateur**. Windows demande l’élévation au lancement ; si elle est refusée, l’interface ne démarre pas. La CLI et le MCP héritent des droits du processus qui les lance.

Téléchargez le [setup hors ligne Windows x64](https://github.com/MrMybal/CyDSize/releases/download/v0.2.13/CyDSize-0.2.13-win-x64-setup.exe) ou le [portable autonome complet](https://github.com/MrMybal/CyDSize/releases/download/v0.2.13/CyDSize-0.2.13-win-x64-portable.zip). Le setup installe pour l’utilisateur courant, propose `%LOCALAPPDATA%\Programs\CyDSize`, permet de choisir un autre dossier accessible en écriture et ajoute un raccourci **CyDSize** au menu Démarrer. La version 0.2.13 conserve les chemins des installations existantes. Pour déplacer une copie installée, suivez la procédure de désinstallation et de réinstallation du manuel. Extrayez tout le portable dans son propre dossier ; conservez `_cyinstall/` et `CyInstallerUpdate.exe` avec lui. Les deux éditions utilisent **Options → Mises à jour → Rechercher des mises à jour**, leur propre moteur CyInstaller, la fermeture normale et la relance.

Ouvrez `CyDSize.exe` ou `Launch-French.cmd`. Les préférences, l’historique de corbeille et les données de l’assistant restent dans `data/` ; les mises à jour gérées et retours arrière le conservent. Fermez CyDSize avant de déplacer tout le dossier portable. Pour migrer un ancien portable non géré, extrayez la nouvelle archive complète à part et transférez uniquement `data/`. Les deux éditions conservent Python pour les scripts existants. Consultez [l’installation, les mises à jour et la migration](Documentation/Documentation.html#/fr/updates).

Cette release utilise explicitement le **mode de vérification GitHub** : dépôt configuré, HTTPS et SHA-256, sans signature cryptographique de l’éditeur ni clé de signature. Le dépôt de distribution public fournit les téléchargements et les métadonnées de mise à jour sans authentification GitHub. Aucun jeton GitHub n’est embarqué. Les anciennes installations locales Ed25519 ne peuvent pas revenir à ce mode par mise à jour ordinaire ; utilisez la [migration documentée](Documentation/Documentation.html#/fr/updates/migration).

Pour l’aide, ouvrez [Documentation/Documentation.html](Documentation/Documentation.html#/fr/overview) depuis le dossier local des sources ou de compilation, avec son dossier `DocData/` complet, ou appuyez sur F1 dans l’application. Le lecteur CyDoc 0.2.0 propose un arbre des sujets, une recherche par section (**Ctrl+K**), un parcours guidé et le passage anglais/français sur le même sujet. Les captures, schémas et le graphe d’intégration s’ouvrent dans le lecteur et fonctionnent hors ligne. L’affichage des sources sur GitHub n’exécute pas le manuel HTML.

## Sources, compilation et bibliothèques nécessaires

<details>
<summary>Compiler l’application et son environnement d’automatisation facultatif</summary>

La compilation requiert Windows x64, Git, les outils C++ Visual Studio 2022 avec CMake 3.24+, Python 3.11+ et les fichiers de développement de libcurl avec prise en charge de TLS. Pour assembler le portable, utilisez libcurl statique x64 avec Schannel et `CURL_STATIC_CRT=ON`. Indiquez son dossier d’installation dans `CURL_ROOT` si CMake ne le trouve pas. Node.js 22+ est nécessaire uniquement pour régénérer le manuel. Les sources sont disponibles dans le dépôt indiqué.

```powershell
git clone https://github.com/MrMybal/CyDSize.git
cd CyDSize
python tools/bootstrap.py
python tools/build.py
.\build\native\bin\Release\CyDSize.exe
```

`bootstrap.py` récupère les révisions exactes de `dependencies.lock.json`. CyUI 1.3.0 est épinglé au commit `1e9ed1f` et compilé depuis `external/CyUI-Chat` avec les sources Dear ImGui fournies par CyUI. Si le cache CMake pointe vers un ancien checkout CyUI, reconfigurez avec `-DCYDSIZE_CYUI_SOURCE_DIR=external/CyUI-Chat` depuis la racine du dépôt. CyMCPSDK 0.8.0 est épinglé au commit `721df76`. Pour utiliser une copie séparée à cette révision, indiquez son dossier source dans la variable de cache CMake `CYDSIZE_MCP_SOURCE_DIR`. La compilation native utilise aussi nlohmann/json, Direct3D 11 et les API Shell de Windows. Le manuel généré est inclus et copié près de l’exécutable. La commande suivante le régénère.

```powershell
.\tools\build-docs.ps1
```

L’outillage documentaire est épinglé à **CyDoc 0.2.0**, commit `9837f81`. Cette commande recompile le lecteur, contrôle le manuel et vérifie les traductions, les anciennes routes et les ressources locales. Les sources et consignes de maintenance se trouvent dans [.CyDocBuild/README.md](.CyDocBuild/README.md) ; seul l’export `Documentation/` complet est distribué avec l’application.

Le [manuel d’automatisation](Documentation/Documentation.html#/fr/automation) décrit la CLI, le SDK Python et MCP. Le [manuel du SDK C++](Documentation/Documentation.html#/fr/cpp-sdk) décrit l’édition de liens et les API d’analyse et de corbeille.

Après la compilation, lancez `python tools/package.py` pour assembler le portable dans `dist/CyDSize`, puis `python tools/archive.py` pour créer le ZIP Windows x64 et son empreinte SHA-256. Le script de paquetage indique l’archive Python embarquée et l’empreinte requise.

Pour produire le setup hors ligne, le portable géré complet et les payloads de mise à jour, utilisez la release officielle Windows x64 **CyInstaller 0.1.0**, épinglée dans [.cyinstaller/engine.lock.json](.cyinstaller/engine.lock.json). Vérifiez son empreinte GitHub et `SHA256SUMS.txt` avant exécution ; conservez l’archive vérifiée à côté des deux exécutables extraits. Utilisez les sources au commit verrouillé pour les notices.

```powershell
python tools/release-installer.py --cyinstall build/release-tools/cyinstaller-0.1.0/cyinstall.exe --cyinstaller-source ../CyInstaller
```

Les fichiers sont générés dans `dist/installer/v<VERSION>`. Aucune clé ni aucun workflow de signature n’est utilisé. Pour une release suivante compatible en mode GitHub, passez le `update.json` précédent avec `--previous`. Utilisez `tools/verify-installer.ps1 -CyInstall <moteur-vérifié> -Release <dossier-de-release>` pour les contrôles isolés du setup, des portables/mises à jour, de l’intégrité et du retour arrière. Consultez [.cyinstaller/README.md](.cyinstaller/README.md) pour le contrat de publication et de migration de confiance.

</details>

---

## Licence

CyDSize est distribué sous la [licence publique générale GNU version 3](LICENSE) (`GPL-3.0-only`). Les composants tiers conservent leurs propres conditions.

### Bibliothèques tierces

| Bibliothèque · sources | Licence · texte | Utilisation / périmètre |
| --- | --- | --- |
| [CyUI](https://github.com/MrMybal/CyUI) | [MIT](licenses/CyUI-MIT.txt) | Interface graphique native et rendu Markdown du chat. |
| [Dear ImGui](https://github.com/ocornut/imgui) | [MIT](licenses/ImGui-MIT.txt) | Interface immédiate et adaptateurs Win32/Direct3D, via la révision CyUI verrouillée. |
| [CyDoc](https://github.com/MrMybal/CyDoc) | [MIT](licenses/CyDoc-MIT.txt) | Génération du manuel et lecteur hors ligne fourni. Les outils Node servent à la compilation. |
| [CyInstaller](https://github.com/MrMybal/CyInstaller) | [MIT](https://github.com/MrMybal/CyInstaller/blob/v0.1.0/LICENSE) | Setup hors ligne, portable géré et moteur local de mise à jour/retour arrière ; notices complètes avec les releases. |
| [CyMCPSDK](https://github.com/MrMybal/CyMCPSDK) | MIT | Chat natif, registre partagé et transports MCP. |
| [libcurl](https://curl.se/libcurl/) | Licence curl | Client HTTP(S) natif. |
| [nlohmann/json](https://github.com/nlohmann/json) | [MIT](licenses/nlohmann-json-MIT.txt) | Rapports JSON natifs, préférences et historique. |
| [JetBrains Mono](https://github.com/JetBrains/JetBrainsMono) | [SIL OFL 1.1](licenses/JetBrainsMono-OFL.txt) | Police monospace intégrée à l’interface native via CyUI. |
| [CPython](https://www.python.org/) | [PSF et notices des composants](https://docs.python.org/3.11/license.html) | Environnement portable privé pour le SDK Python et le lanceur de compatibilité. |

Ce tableau est un index. Conservez les [notices tierces complètes](licenses/THIRD_PARTY.md), celles du lecteur dans `Documentation/DocData/` et les métadonnées de licences des dépendances Python des versions portables. Les révisions exactes des sources figurent dans [dependencies.lock.json](dependencies.lock.json).

## Références et liens

- [Manuel français](Documentation/Documentation.html#/fr/overview) · [English manual](Documentation/Documentation.html#/en/overview).
- [Dépôt des sources](https://github.com/MrMybal/CyDSize) · [Suivi des problèmes](https://github.com/MrMybal/CyDSize/issues).
- [Notes de version](VERSION.fr.md) · [CyUI](https://github.com/MrMybal/CyUI) · [CyDoc](https://github.com/MrMybal/CyDoc) · [CyMCPSDK](https://github.com/MrMybal/CyMCPSDK).
