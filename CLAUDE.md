# PlagueTaleGO — Guide pour les agents Claude

> Document d'équipe (3 Game Programmers). **Source de vérité : ce dépôt.**
> Une copie miroir est tenue dans le Project claude.ai « Plague Tale GO » (voir § Maintenance).

## Le projet

- **GO-like** (inspiré de Hitman GO) dans l'univers **A Plague Tale**. Projet d'école M1 (1er trimestre), équipe GP / GA / GD / LD.
- **Deadline : janvier 2027.**
- **Unreal Engine 5.8** (5.8.3), C++. Deux modules : `PlagueTaleGO` (runtime, le jeu) et `PlagueTaleGOEditor` (éditeur uniquement, Level Editor).
- **Cible : Desktop uniquement**, contrôle à la souris (le menu principal se joue aussi entièrement au clavier).
- L'équipe découvre UE et le C++ cette année : Commenter tout mécanisme UE non évident.
- Les **mécaniques ne sont pas figées**. Ne pas inventer de règle de jeu : en cas de doute sur une mécanique, **demander plutôt que supposer**.

## Travailler sur ce dépôt depuis l'app Claude

L'équipe utilise l'app Claude, pas Claude Code : les CLAUDE.md ne sont **pas chargés automatiquement**.

1. En début de tâche, lire ce fichier.
2. Avant de lire ou modifier du code dans un dossier, lire le CLAUDE.md le plus proche (voir Index).
3. Le dépôt est sur le PC du dev (dossier lié à la session) : modifier les fichiers sur place, jamais en les réécrivant de mémoire.
4. Les fichiers source sont en **LF dans le dépôt** et en **CRLF sur les postes Windows** (conversion Git `core.autocrlf`), en UTF-8
   (avec BOM pour la plupart des fichiers récents) : conserver les fins de ligne et l'encodage du fichier tel qu'il est sur le disque.
5. Claude ne peut ni compiler ni lancer l'éditeur : à la fin d'une modification C++, dire ce qu'il faut vérifier (compilation, test en PIE, réglage d'un BP).
6. Ne jamais committer ni pousser sans demande explicite.

## Index des CLAUDE.md

| Fichier | Contenu |
|---|---|
| `/CLAUDE.md` | Ce fichier : projet, dépôt, assets, niveaux, git, glossaire |
| `/Source/PlagueTaleGO/CLAUDE.md` | Architecture C++, invariants, normes de code, recettes, registre des entités |
| `/Source/PlagueTaleGO/Audio/CLAUDE.md` | Système audio : architecture, invariants, recettes, registre des événements sonores |
| `/Source/PlagueTaleGO/BlueDust/CLAUDE.md` | Poussière bleue (traces du joueur) : règles, API pour le Ver et la Statue, contrat du Niagara, recettes |
| `/Source/PlagueTaleGO/Progression/CLAUDE.md` | Enchaînement des niveaux (séquence, recommencer, suivant, fondu, sauvegarde, déblocage) et écran de fin de niveau (`UI/`) |
| `/Source/PlagueTaleGO/Entities/Creature/CLAUDE.md` | La Créature (le Ver) : corps visible (spline, piques, désagrégation), contrat des assets |
| `/Source/PlagueTaleGO/MainMenu/CLAUDE.md` | Menu principal : écran titre, sélection des niveaux sur un rail, rapprochement, lancement, construction de la scène |
| `/Source/PlagueTaleGO/UI/CLAUDE.md` | Widgets génériques des menus (bouton, icône, option, slider, selectbox, écran navigable), interface en jeu, menu pause, paramètres (`Settings/`) |
| `/Source/PlagueTaleGO/UI/Theme/CLAUDE.md` | Thème de l'interface : tokens (palette, rôles de texte), styles par famille, Board Text / Board Panel, animations des boutons |
| `/Source/PlagueTaleGOEditor/CLAUDE.md` | Level Editor : données (`Level/`), outil (module éditeur), invariants, recettes d'extension, décisions |

## Plan du dépôt

```
Source/PlagueTaleGO/        Code C++ du jeu (voir son CLAUDE.md)
Source/PlagueTaleGOEditor/  Code C++ de l'éditeur : Level Editor (voir son CLAUDE.md). Jamais compilé dans le jeu
Content/                    Assets .uasset / .umap (binaires, Git LFS)
Config/                     Default*.ini : GameMode par défaut, map de démarrage, inputs
Scripts/Python/             Scripts Python lancés DANS l'éditeur (Tools > Execute Python Script), ex. génération d'assets
                            (plugins PythonScriptPlugin + EditorScriptingUtilities, éditeur uniquement)
PlagueTaleGO.uproject
```

- **Ne jamais lire, modifier ni committer** : `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/`, `.vs/`, `.idea/`, `*.sln`, `*.slnx` (générés).
- Les `.uasset` / `.umap` sont binaires : Claude ne peut ni les lire ni les modifier. Décrire les étapes à faire dans l'éditeur.
- Config actuelle : map de démarrage `Levels/MainMenu/L_MainMenu` (menu principal, GameMode `BP_MainMenuGameMode` réglé dans sa map), GameMode par défaut `BP_BoardGameMode` (niveaux de plateau, dans `Levels/Levels/`).

## Qui touche à quoi

- **Devs (GP)** : tout le C++ et tous les Blueprints.
- **LD / GA** : uniquement la **construction des niveaux** : le plateau avec le **Level Editor**, le décor librement dans l'éditeur UE. Aucun scripting Blueprint attendu de leur part.
- **GD / LD** : peuvent créer et régler les **Data Assets de définition** (types de cases, d'entités, d'objets) utilisés par le Level Editor.
- Les Blueprints sont des **sous-classes minces** des classes C++ (mesh, matériaux, valeurs de réglage). La logique de jeu reste en C++.
- Conséquence : toute donnée qu'un LD doit régler est un `UPROPERTY(EditAnywhere)` commenté et rangé dans une catégorie claire (ex. `Board|Level`).
- **Interface** : toute l'équipe peut régler le thème : tokens (Project Settings > Game > Board UI Theme), Data Assets de style (`UI/Styles/`), Designer et animations des WBP. Pas de scripting Blueprint (devs). Guide : document partagé « Guide du thème UI — Plague Tale GO » (https://claude.ai/artifact/9WP3F4si75tvwpnxrncWsr). Détails techniques : `/Source/PlagueTaleGO/UI/Theme/CLAUDE.md`.
- **Sons** : tout le monde peut en intégrer (bibliothèque `DA_AudioLibrary`, Sound Overrides des Data Assets, ambiance d'un niveau). Guide : document partagé « Guide audio — Plague Tale GO » (https://claude.ai/artifact/KmwHnSM7EVKp6SkPsw19jZ). Créer un nouvel événement sonore reste un travail de dev.

### Construire un niveau

Le plateau (cases, types, liens, entités, objets) se configure **uniquement avec le Level Editor**.
Guide utilisateur (LD / GA) : document partagé « Guide du Level Editor — Plague Tale GO » (https://claude.ai/artifact/QJjZaKR7saJu2GxhgbjC9h).
Détails techniques, état d'avancement et recettes : `/Source/PlagueTaleGOEditor/CLAUDE.md`.

1. Placer **un seul** `BP_Board` : sa position est l'origine de la grille, `CellSize` la taille d'une case.
2. Construire le plateau avec le **mode « Board Editor »** (liste déroulante des modes de l'éditeur > Board Editor) :
   poser / tracer les cases, sélectionner une case pour régler ses entités (départ joueur…), puis « Submit ».
   Niveau construit avant le Level Editor : le migrer d'abord avec la commande console `BoardEditor.ImportLegacy`.
3. Placer une `CameraActor` avec le tag `BoardCamera`.
4. Le décor est libre (hors Level Editor).
5. Ambiance sonore : acteur **Ambient Sound** posé dans le niveau (guide audio, § « Ambiance d'un niveau »).
6. Ajouter la map à `Content/Data/Levels/DA_LevelSequence` (liste `Levels`, dans l'ordre de jeu) : sans ça, pas de bouton « Next » vers elle.
7. Poser sa zone dans le menu : un `BP_MenuLevelNode` dans `L_MainMenu`, le long du rail (`/Source/PlagueTaleGO/MainMenu/CLAUDE.md` § 6) : sans ça, le niveau n'est pas sélectionnable.

Ne pas placer ni régler d'`ABoardNode` à la main : elles sont générées par le Level Editor.

## Assets (Content/)

État actuel des conventions :

| Préfixe | Type | Dossier |
|---|---|---|
| `BP_` | Blueprint | `Blueprints/` (sous-dossier par domaine, ex. `Blueprints/Board/`) |
| `IA_` / `IMC_` | Input Action / Input Mapping Context | `Input/` |
| `M_` / `MI_` | Material / Material Instance | `Materials/` |
| `L_` | Niveaux (pas de préfixe pour l'instant) | `Levels/` |
| `SM_` | Static Meshes | `StaticMesh/` |
| `DA_` | Data Asset de définition du Level Editor (`DA_Node_`, `DA_Entity_`, `DA_Item_`) | `Data/Nodes/`, `Data/Entities/`, `Data/Items/` |
| `SW_` / `MSS_` | Sound Wave / MetaSound Source (pas de Sound Cue) | `Assets/Audio/SFX/`, `Assets/Audio/Music/`… |
| `SC_` | Sound Class (catégorie de volume) | `Audio/Classes/` |
| `ATT_` / `SCon_` | Sound Attenuation / Sound Concurrency | `Audio/Settings/` |
| `DA_AudioLibrary` | Bibliothèque des sons (une seule, choisie dans Project Settings > Board Audio) | `Data/Audio/` |
| `NS_` | Niagara System | `FX/` |
| `WBP_` | Widget Blueprint (interface) | `UI/Widgets/` (génériques : boutons, lignes d'option), `UI/HUD/MainMenu/` (écrans du menu), `UI/HUD/Level/` (en jeu) |
| `T_` / `T_Icon_` | Texture / icône de bouton | `Assets/Textures/`, `Assets/Textures/Icons/` |
| `DA_ButtonStyle_` / `DA_RowStyle_` / `DA_SliderStyle_` / `DA_ComboBoxStyle_` / `DA_PanelStyle_` | Styles du thème (Data Assets `Menu Button Style`, `Menu Widget Style`, `Menu Slider Style`, `Menu Combo Box Style`, `Menu Panel Style`) | `UI/Styles/` |
| `Font_` / `FontFace_` | Police (asset *Font*, choisi dans les rôles de texte) / Font Face importée (`FontFace_<Nom>_<Typeface>`) | `UI/Fonts/` |
| `T_UI_` / `M_UI_` / `MI_UI_` | Textures d'interface (9-slice…) / matériaux d'interface (domaine User Interface) | `Assets/Textures/UI/`, `Materials/UI/` |
| `WBP_ThemeGallery` | Galerie de test du thème (jamais référencée en jeu) | `UI/Debug/` |
| `DA_LevelSequence` | Ordre des niveaux (un seul) | `Data/Levels/` |
| `DA_CreatureBody_` | Style du corps de la Créature (Data Asset `Creature Body Style`) | `Data/Creature/` |

- Pour un nouveau type d'asset, suivre la convention UE usuelle (`SM_` Static Mesh, `T_` Texture, `WBP_` Widget, `NS_` Niagara…).
- `Sandbox/` : tests et prototypes, ne jamais les référencer depuis un niveau ou une classe de production. Le Level Editor ignore les Data Assets de ce dossier.
- `Developers/` : dossiers personnels.
- Les assets binaires ne se fusionnent pas : prévenir l'équipe avant de modifier un BP ou un niveau partagé.

## Git

- `main` = stable, `develop` = intégration. Les PR visent `develop`.
- Branches : `feature/<sujet>`, `fix/<sujet>`, `docs/<sujet>` (les anciennes `feature-xxx` restent telles quelles).
- Commits au format **Conventional Commits**, description en français :
  `type(scope): description`
  - types : `feat`, `fix`, `refactor`, `docs`, `chore`
  - scopes : `board`, `gameflow`, `entities`, `player`, `items`, `core`, `leveleditor`, `content`, `config`, `docs`, ou tout autre assocaitions en rapport avec la feature développée.
  - ex. : `feat(gameflow): ajout de l'état EnemyTurn`
- Git LFS est configuré pour les assets (`.gitattributes`).

## Glossaire

| Terme (FR) | Code | Sens |
|---|---|---|
| Plateau / grille | `ABoard`, `UBoardSubsystem` | La grille du niveau et l'autorité qui la gère |
| Case | `ABoardNode` | Une position de la grille, repérée par `GridCoord` (`FIntPoint`). Acteur généré par le Level Editor |
| Layout | `FBoardLayout` (`ABoard::Layout`) | Description complète du plateau d'un niveau : source de vérité |
| Lien | `FBoardLink` | Passage explicite entre deux cases voisines (4 directions, pas de diagonale). Pas de lien = pas de passage |
| Type de case | `UBoardNodeType` | Data Asset : visuel + comportements d'une case |
| Comportement | Gameplay Tag `Board.Node.*` | Règle portée par un type de case (ex. `Board.Node.Exit`) |
| Case de sortie | comportement `Board.Node.Exit` | L'atteindre fait gagner |
| Définition | `UBoardDefinition` | Data Asset manipulé par le Level Editor (type de case, d'entité, d'objet) |
| Réglages | `UBoardPlacementSettings` | Paramètres propres à un élément placé (ex. patrouille d'un ennemi) |
| Brouillon / Submit | Level Editor | Copie du layout en cours d'édition / validation + écriture dans le Board |
| Pion / entité | `ABoardPawn` | Tout acteur qui occupe une case (joueur, futurs ennemis) |
| Intention | `FPlayerIntent` | Ce que le joueur veut faire (clic sur une case…), interprétée par l'état courant |
| État | `UGameFlowState` | Une étape de la partie (tour joueur, tour ennemi, victoire…) |
| Objet | `UBoardItem` | Objet posé sur une case (système pas encore conçu) |
| Événement sonore | tag `Audio.*`, `UBoardAudioSubsystem` | Moment du jeu qui joue un son ; la bibliothèque `DA_AudioLibrary` dit lequel |
| Poussière bleue / trace | `UBlueDustTrailComponent`, `FBlueDustTrace` | Trace laissée par le joueur sur ses dernières cases (N-1, N-2…), lue par les ennemis |
| Séquence de niveaux | `UBoardLevelSequence` (`DA_LevelSequence`) | Ordre de jeu des niveaux ; définit le « niveau suivant » |
| Écran de fin | `UBoardLevelEndWidget` (`WBP_LevelEnd`), `ABoardHUD` | Écran affiché à la victoire : infos du niveau, Restart / Menu / Next |
| Menu principal | `L_MainMenu`, `UMainMenuSubsystem`, `EMainMenuScreen` | Map d'ouverture : écran titre, sélection des niveaux, rapprochement, lancement |
| Rail / zone de niveau | `AMenuLevelRail`, `AMenuLevelNode` | Fil (spline) sur lequel glisse la caméra de la sélection / emplacement cliquable d'un niveau sur ce fil |
| Rapprochement | écran `LevelFocus` | Caméra rapprochée sur une zone + panneau d'infos (Commencer / Quitter) |
| Déblocage | `UBoardLevelFlowSubsystem::IsLevelUnlocked` | Niveau N jouable si N-1 terminé |
| Interface en jeu | `UBoardGameHUDWidget` (`WBP_GameHUD`) | Boutons icônes Pause / Relancer pendant la partie |
| Menu pause | `UBoardPauseMenuWidget` (`WBP_PauseMenu`), `ABoardHUD` | Jeu en pause, fond flouté : Fermer, Relancer, Menu, Précédent / Suivant |
| Paramètres | `UBoardSettingsWidget` (`WBP_Settings`), `UBoardGameUserSettings` | Mode d'affichage, résolution, volumes ; ouverts depuis l'écran titre |
| Corps (visible) de la Créature | `UCreatureBodyComponent`, `ACreatureBody`, `UCreatureBodyStyle` | Spline qui suit la tête et piques posés autour ; purement visuel (les cases restent bloquées par `ACreaturePawn`) |
| Thème / token | `UBoardUIThemeSettings`, tags `UI.Color.*` / `UI.Text.*` | Valeurs partagées de l'interface (couleurs de la palette, rôles de texte) réglées dans Project Settings > Board UI Theme |
| Rôle de texte | `FBoardTextStyle` (tag `UI.Text.*`) | Police, taille et couleur d'une catégorie de textes (titre, bouton…) |
| Style (d'interface) | `UBoardUIStyle` et sous-classes (`UMenuButtonStyle`…) | Data Asset d'apparence d'une famille de widgets, choisi par instance |
| Board Text / Board Panel | `UBoardTextBlock`, `UBoardPanel` | Texte et panneau dont l'apparence vient du thème (palette UMG > Board) |
| Canal de volume | `FBoardVolumeChannel` | Volume réglable par le joueur (une Sound Class), déclaré dans Project Settings > Board Audio |

## Maintenance de ces fichiers

- Si un changement rend un CLAUDE.md faux (nouveau dossier, nouvelle règle, nouvelle entité), le mettre à jour **dans le même commit**.
- Quand un dossier grossit ou a ses propres règles, proposer un CLAUDE.md dédié et l'ajouter à l'Index. Pistes : `Turns/`, `Entities/`, `Board/`, `Items/`, `Camera/`.
- Garder ces fichiers **courts** : règles et pointeurs, pas de documentation exhaustive.
- Après modification d'un CLAUDE.md, mettre à jour sa copie dans le Project claude.ai (même chemin, ex. `PlagueTaleGO/CLAUDE.md`) si le Project est attaché à la session.
