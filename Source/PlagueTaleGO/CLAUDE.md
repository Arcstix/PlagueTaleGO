# Source/PlagueTaleGO — Code C++

> Lire d'abord `/CLAUDE.md` (racine). Ce fichier couvre l'architecture et les normes du module `PlagueTaleGO`.

## Carte du module

```
PlagueTaleGO.h/.cpp     Module + catégorie de log LogPlagueTaleGO
PlagueTaleGO.Build.cs   Dépendances : Core, CoreUObject, Engine, InputCore, EnhancedInput, GameplayTags, DeveloperSettings, Niagara, UMG, Slate, SlateCore (+ UnrealEd en éditeur)
Audio/                  Sons : UBoardAudioSubsystem (seul lecteur), UBoardAudioLibrary (tag Audio.* → son), tags Audio.*.
                        Documenté dans Audio/CLAUDE.md (avec le registre des événements sonores)
BlueDust/               Poussière bleue : UBlueDustTrailComponent (traces du joueur, API pour les ennemis),
                        ABlueDustVisual (segment Niagara). Documenté dans BlueDust/CLAUDE.md
Board/                  Plateau : ABoard (grille, porte le layout, traits des liens ; surbrillance néon dans un calque séparé
                        LinkHighlightMeshes, matériau LinkHighlightMaterial forcé par le code : SetLinkHighlighted /
                        ClearLinkHighlights), ABoardNode (case générée),
                        UBoardSubsystem (graphe, occupation, validation des déplacements, FindPath),
                        BoardTypes.h (FBoardLink, EBoardDirection), BoardTags.h (Gameplay Tags Board.Node.*)
Level/                  Données du Level Editor : FBoardLayout, définitions (Data Assets), réglages, validation.
                        Documenté dans /Source/PlagueTaleGOEditor/CLAUDE.md
Turns/                  Déroulé de la partie : UGameFlowSubsystem (chef d'orchestre), UGameFlowState (base),
                        GameFlowType.h (FPlayerIntent), States/ (un fichier par état)
Entities/               Pions : ABoardPawn (base abstraite), Player/APlayerPawn (+ UPlayerPlacementSettings),
                        Creature/ACreaturePawn (la Créature, le Ver). Corps visible : Entities/Creature/CLAUDE.md
Player/                 ABoardPlayerController (entrées souris → intentions). Ne pas confondre avec Entities/Player/
Camera/                 ABoardCameraRig (bras + caméra, pose cible lissée ; effet maintenu tremblement + zoom par-dessus la pose :
                        StartImpact / StopImpact, FBoardCameraImpact ; effet ponctuel tremblement + zoom
                        tourné vers un point : PlayPulse, FBoardCameraPulse ; vignette de poussière post-process sur les bords :
                        StartVignette / StopVignette, FBoardCameraVignette ; vague ponctuelle sur tout l'écran : PlayVignetteWave,
                        FBoardCameraVignetteWave), comportements (UBoardCameraBehavior : Fixed, Hitman)
Core/                   ABoardGameMode (fait apparaître les pions, lance la partie, HUD Class = ABoardHUD)
Progression/            Enchaînement des niveaux : UBoardLevelFlowSubsystem (Game Instance : recommencer, suivant, menu,
                        fondu, sauvegarde), UBoardLevelSequence (ordre des niveaux), UBoardLevelSettings.
                        Documenté dans Progression/CLAUDE.md (avec UI/)
MainMenu/               Menu principal (map L_MainMenu) : AMainMenuGameMode, UMainMenuSubsystem (seul à changer d'écran et de
                        caméra), AMainMenuPlayerController, AMainMenuHUD, AMenuLevelRail (rail + caméra), AMenuLevelNode (zone
                        d'un niveau), UI/ (écrans : titre, sélection, panneau d'infos). Documenté dans MainMenu/CLAUDE.md
UI/                     ABoardHUD (crée les widgets, observe le GameFlow, seul à gérer la pause), interface en jeu (UBoardGameHUDWidget),
                        menu pause (UBoardPauseMenuWidget), écran de fin (UBoardLevelEndWidget, Progression/CLAUDE.md),
                        widgets génériques des menus (UMenuScreenWidget, UMenuNavigableWidget, UMenuButtonWidget, UMenuOptionWidget,
                        UMenuSliderWidget, UMenuComboBoxWidget). Documenté dans UI/CLAUDE.md
                        Theme/ : thème de l'interface (tokens UBoardUIThemeSettings, styles UBoardUIStyle et sous-classes, UBoardTextBlock,
                        UBoardPanel). Documenté dans UI/Theme/CLAUDE.md
Settings/               Paramètres du joueur : UBoardGameUserSettings (sous-classe de UGameUserSettings : volumes),
                        UI/UBoardSettingsWidget (panneau des paramètres). Documenté dans UI/CLAUDE.md
Items/                  UBoardItem (base), ULightArtefact (artefact de lumière ; feedback : fondu des cases + flash photo
                        ALightArtefactFlash, réglages dans BP_LightArtefact > Item|Feedback ; aperçu du choix, façon lampe de Darkwood (12/12/2026) : un cercle de lumière autour du joueur et un cône doux
                        ALightArtefactBeam par direction, plus fort sur la direction survolée, réglages Item|Preview, matériau
                        M_LightBeamPreview généré par Scripts/Python/create_light_beam_preview_material.py), pickups.
                        Aperçu du choix d'un objet directionnel : UBoardItem::ShowDirectionPreview / SetPreviewHoveredOption /
                        HideDirectionPreview (base : cases colorées), appelés par UItemUseState
```

Ajouter une dépendance de module : `PlagueTaleGO.Build.cs`, puis régénérer les fichiers projet.

## Architecture

### Démarrage d'une partie
1. `UBoardSubsystem::OnWorldBeginPlay` construit le graphe (avant les `BeginPlay` des acteurs) : cases `ABoardNode` + liens du layout. Il vérifie que la scène correspond au layout et relance la validation (résultats dans le log).
2. `ABoardGameMode::StartPlay` → `Super::StartPlay()` → `SpawnBoardEntities()` : pour chaque entité du layout, crée le pion (spawn différé), lui passe ses réglages (`ApplyPlacementSettings`), puis `SnapToNode` l'enregistre dans le Board.
3. `UGameFlowSubsystem::StartGame(PlayerPawn)` lance la machine à états.

`ABoardHUD::BeginPlay` (pendant l'étape 2) lance le fondu d'entrée et s'abonne à `OnStateChanged` (écran de fin à la victoire, bouton Pause caché à la défaite) et à `UBoardLevelFlowSubsystem::OnTransitionStarted` (interface cachée avant le fondu).

### Un tour joueur
```
Clic → ABoardPlayerController (CanPlayerAct ?) → FPlayerIntent
     → UGameFlowSubsystem::SubmitPlayerIntent → état courant::HandleIntent
     → APlayerPawn::RequestMove → UBoardSubsystem::TryMovePawn (valide + met à jour l'occupation)
     → ABoardPawn::BeginMove (lerp) + UBoardSubsystem::OnPawnMoved (poussière bleue…) → OnMoveFinished → état::Finish()
     → UGameFlowSubsystem::DecideNextState
```

### State Machine (actuelle)
```
Start ──► ItemUse (si objet en attente) ──► PlayerMove
      └─► PlayerMove
PlayerMove ──► Victory    (si case de sortie)
           └─► EnemyTurn
EnemyTurn  ──► Defeat     (si joueur attrapé)
           └─► début du tour joueur (ItemUse ou PlayerMove)
Victory, Defeat : terminaux (DecideNextState renvoie nullptr). La suite (recommencer, niveau suivant) passe par
                       un changement de map : Progression/CLAUDE.md
```

## Invariants (ne pas casser)

1. **`UBoardSubsystem` est la seule autorité sur le plateau** : graphe, occupation, validation des déplacements. L'occupation ne change **que** dans `SetPawnNode`. Pour déplacer un pion : `TryMovePawn` (ou `SnapToNode` au spawn), jamais un simple `SetActorLocation`.
2. **Une case ne connaît pas ses voisines** : deux cases sont reliées **uniquement** si un lien explicite existe dans `ABoard::Layout.Links` (tracé dans le Level Editor). Un lien relie deux voisines orthogonales, pas de diagonale.
3. **`UGameFlowSubsystem` est le seul à changer d'état.** Toutes les transitions sont dans `DecideNextState`, nulle part ailleurs. Un état ne crée jamais d'autre état : il fait son travail puis appelle `Finish()`.
4. **Un état s'abonne aux délégués dans `Enter()` et s'en désabonne dans `Exit()`.**
5. **Le controller ne contient aucune logique de tour** : il vérifie `CanPlayerAct()`, construit un `FPlayerIntent` et le soumet. C'est l'état courant qui interprète l'intention.
6. **Un pion demande, le Board valide** : `RequestMove` → `TryMovePawn`. `BeginMove` suppose la case déjà validée.
7. **Un seul `ABoard` et un seul départ joueur par niveau.** Le pion joueur est identifié par `Cast<APlayerPawn>`.
8. **Le code éditeur (`ABoard`, `ABoardNode`, `Level/`) ne dépend pas des subsystems** : `UGameFlowSubsystem` n'existe qu'en Game/PIE, et le graphe de `UBoardSubsystem` n'est construit qu'au lancement de la partie.
9. **Le layout du `ABoard` est la source de vérité du plateau** et seul le Level Editor l'écrit. Les `ABoardNode` sont générées ; une règle de jeu liée à une case se teste par comportement (`HasBehavior(BoardTags::…)`), jamais par nom d'asset ni par classe. Voir les invariants du Level Editor dans `/Source/PlagueTaleGOEditor/CLAUDE.md`.
10. **Un son de gameplay passe toujours par `UBoardAudioSubsystem`**, avec un tag `Audio.*` : jamais de `USoundBase*` en dur ni de `UGameplayStatics::PlaySound*` dans le gameplay. Voir `Audio/CLAUDE.md`.
11. **La poussière bleue se lit et se modifie uniquement par `UBlueDustTrailComponent`** (`APlayerPawn::GetBlueDustTrail()`), jamais par ses visuels. Voir `BlueDust/CLAUDE.md`.
12. **Un changement de niveau passe toujours par `UBoardLevelFlowSubsystem`**, jamais par un `OpenLevel` direct ; l'ordre des niveaux n'existe que dans `DA_LevelSequence`. L'UI observe le jeu, elle ne décide d'aucune règle. Deux maps se comparent uniquement par `UBoardLevelSequence::GetPackageName` (préfixe PIE). Voir `Progression/CLAUDE.md`.
13. **Dans le menu, `UMainMenuSubsystem` est le seul à changer d'écran et de caméra** ; widgets et controller lui envoient des demandes (`Request*`). Les boutons de menu ne sont jamais focusables (clavier par Enhanced Input). Voir `MainMenu/CLAUDE.md`.
14. **En jeu, `ABoardHUD` est le seul à mettre en pause et à en sortir** ; quitter le niveau depuis l'interface passe par ses `Request*`. Les volumes du joueur passent uniquement par `UBoardAudioSubsystem::Get/SetChannelVolume`. Voir `UI/CLAUDE.md`.
15. **Couleurs et polices de l'interface = tokens du thème** (Project Settings > Board UI Theme), via un style ou un Board Text : jamais de couleur ni de police en dur dans le code ou réglée à la main dans un WBP de production. Voir `UI/Theme/CLAUDE.md`.

## Normes C++

**Nommage** : standard UE (`A`/`U`/`F`/`E`/`I`/`T`, booléens en `b`, PascalCase). Paramètre entrant en conflit avec un membre : préfixe `In` (`InTargetNode`). Enums : `UENUM(BlueprintType) enum class EXxx : uint8`.

**Fichiers** : un fichier par classe, nommé **sans le préfixe** (`BoardNode.h` pour `ABoardNode`). Les types partagés d'un domaine vont dans `<Domaine>Types.h` (`BoardTypes.h`, `GameFlowType.h`).

**Includes** :
- même dossier : `#include "Board.h"`
- autre dossier : `#include "PlagueTaleGO/Board/BoardNode.h"` (chemin depuis le module, jamais de `../`)
- dans les `.h`, déclarations anticipées (forward declarations) dès que possible ; les includes vont dans le `.cpp`. Le `.generated.h` est toujours le dernier include.

**UPROPERTY** :
- tout membre pointant vers un UObject : `UPROPERTY()` + `TObjectPtr<>` (sinon le garbage collector peut le détruire).
- `EditAnywhere` : données réglées par le LD sur une instance. `EditDefaultsOnly` : configuration de classe dans le BP (assets, inputs). `VisibleAnywhere` : valeur calculée. `VisibleInstanceOnly` : état d'exécution utile au debug.
- `meta = (ClampMin = "...")` sur les valeurs numériques réglables.
- Getters : `UFUNCTION(BlueprintPure)` + `const`, définis directement dans le `.h`.

**Catégories** (sans accents) : `Board`, `Board|Level` (données du layout), `Board|Grid`, `Board|Grid Preview`, `Board|Visuals`, `Board|Edition` (boutons `CallInEditor`), `GameFlow`, `Input`, `Camera`, `Board|Audio` (réglages audio d'un acteur), `Board|Feedback` (retours visuels d'un pion). Data Assets du Level Editor : `Level Editor` (présentation dans l'outil), `Node`, `Node|Visuals`, `Entity`, `Item`, `Audio` (Sound Overrides). Audio : `Audio`, `Audio|Advanced`, `Audio|Defaults`. Poussière bleue : `BlueDust`, `BlueDust|Visuals`, `BlueDust|Debug`, `BlueDust|Niagara Parameters`. Validation : `Validation`. Enchaînement des niveaux : `Progression`, `Transition`. Interface : `UI`. Menu principal : `Menu`, `Menu|Rail`. Thème : `Theme|Palette`, `Theme|Typography` (Project Settings), `Theme` (Board Text, Board Panel) ; styles (Data Assets) : `Text`, `Icon`, `Background`, `Size`, `State`, `Slider`, `Select Box`, `List` ; aperçu Designer : `UI|Preview`. Canaux de volume : `Audio|Volume`. Corps de la Créature : `Creature|Body` (composant, acteur), `Body|Axis`, `Body|Spikes`, `Body|Spikes|Random Ranges`, `Body|Growth`, `Body|Disintegration` (Data Asset de style).

**Data Assets** : leurs propriétés sont `EditAnywhere` (un Data Asset est une instance : `EditDefaultsOnly` les rendrait non modifiables).

**Style** :
- tabulations, accolades sur leur propre ligne, accolades aussi pour les `if` d'une ligne.
- retours anticipés (early return) et vérification des pointeurs (`if (!X) { return; }`), y compris `GetWorld()`.
- Tick : `bCanEverTick = false` par défaut. Si un acteur en a besoin, `bStartWithTickEnabled = false` et activation seulement quand c'est nécessaire (cf. `ABoardPawn`).
- délégués : `DECLARE_DYNAMIC_MULTICAST_DELEGATE_*` nommés `FOn<Événement>`, exposés en `BlueprintAssignable`. Les fonctions qui y répondent sont des `UFUNCTION()` nommées `Handle<Événement>`.
- code éditeur dans `#if WITH_EDITOR` ; messages de debug à l'écran dans `#if !UE_BUILD_SHIPPING`.
- nouveau fichier : commencer directement par `#pragma once` / les includes (pas de texte « Fill out your copyright notice »).

**Logs** : toujours `UE_LOG(LogPlagueTaleGO, <Niveau>, TEXT("[Tag] message en français"))`.
- tags existants : `[Board]`, `[GameFlow]`, `[GameMode]`, `[Controller]`, `[PlayerMove]`, `[Validation]`, `[Audio]`, `[BlueDust]`, `[LevelFlow]`, `[HUD]`, `[MainMenu]`, `[UI]`, `[Settings]`, `[UITheme]`, `[Creature]`, `[CreatureBody]`.
- module éditeur : `UE_LOG(LogBoardEditor, …, TEXT("[BoardEditor] …"))` (`LogPlagueTaleGO` n'est pas exportée).
- `Error` : niveau mal construit ou situation impossible. `Warning` : anormal mais récupérable. `Log` : événement important (changement d'état, spawn). `Verbose` : détail de debug.

**Textes affichés dans l'éditeur** (Level Editor : panneau, messages de validation, noms et tooltips des propriétés des Data Assets du plateau) : **en anglais uniquement** (`LOCTEXT`, `DisplayName`, `ToolTip`). Pas de traduction française (abandonnée le 12/11/2026). Les logs et les commentaires restent en français.

**Commentaires** : en français. Ils expliquent le *pourquoi* et les mécanismes UE non évidents. Chaque classe a un commentaire `/** */` qui décrit son rôle et ce dont elle est responsable. Dans les `.h`, les membres sont regroupés par sections `// --- Section ---`.

## Recettes

**Ajouter un état de partie**
1. Créer `Turns/States/XxxState.h/.cpp`, une classe `UXxxState : public UGameFlowState`.
2. Surcharger `Enter` / `Exit` / `HandleIntent` / `AllowsPlayerInput` selon le besoin. Appeler `Finish()` quand l'état a terminé (possible dès `Enter()`, l'enchaînement est géré).
3. Ajouter la transition dans `UGameFlowSubsystem::DecideNextState`, et nulle part ailleurs.
4. Mettre à jour le schéma de la machine à états et le registre ci-dessous.

**Ajouter un type de pion**
1. Créer une sous-classe de `ABoardPawn` dans `Entities/<Famille>/`.
2. Créer un BP enfant dans `Content/Blueprints/` (mesh, réglages).
3. Créer un Data Asset `BoardEntityType` (`DA_Entity_<Nom>`, `PawnClass` = le BP) : le pion devient plaçable dans le Level Editor. Pas de code de spawn spécifique dans le GameMode, sauf besoin réel.
4. Réglages propres à chaque placement (orientation déjà gérée) : recette « Ajouter des réglages à un type » de `/Source/PlagueTaleGOEditor/CLAUDE.md`.
5. Mettre à jour le registre ci-dessous.

**Ajouter un type de case, un comportement de case, une règle de validation** : voir `/Source/PlagueTaleGOEditor/CLAUDE.md`, § Recettes.

**Ajouter un objet** : le système d'objets n'est pas encore conçu. En discuter avec l'équipe avant d'implémenter.

**Ajouter un son, un événement sonore** : voir `Audio/CLAUDE.md`, § Recettes.

**Faire réagir un élément à la poussière bleue** (Ver, Statue…) : voir `BlueDust/CLAUDE.md`, § API et Recettes.

**Ajouter un niveau au jeu, une info à l'écran de fin, réagir à un changement de niveau** : voir `Progression/CLAUDE.md`, § Recettes.

**Ajouter un niveau au menu, un écran, une info au panneau, un bouton, un style de bouton** : voir `MainMenu/CLAUDE.md`, § Recettes.

**Ajouter une option aux paramètres, un canal de volume, un bouton à la pause** : voir `UI/CLAUDE.md`, § Recettes.

**Ajouter une couleur, un rôle de texte, un style, une animation de bouton, un nouveau type de style** : voir `UI/Theme/CLAUDE.md`, § Recettes.

## Registre des entités, objets et états

> ⚠️ **Agent : quand une entité, un objet ou un état est ajouté, modifié ou supprimé pendant la session, mettre ce registre à jour dans le même changement.** Les mécaniques ne sont pas figées : indiquer le statut (prototype, validé par les GD…).

État au 10/11/2026, pions mis à jour le 27/11/2026 (poussière bleue) :

**Pions**
| Classe | Fichier | BP | Statut |
|---|---|---|---|
| `ABoardPawn` | `Entities/ABoardPawn.h` | — | Base abstraite : occupation, déplacement en lerp (`MoveDuration`), `OnMoveFinished`, `ApplyPlacementSettings` (vide), `EntityType` (type qui l'a créé, renseigné avant `BeginPlay`), `MoveSoundEvent` (son au début d'un déplacement, réglé dans le BP), `GetMoveDuration()` |
| `APlayerPawn` | `Entities/Player/APlayerPawn.h` | `BP_PlayerPawn` | Identifie le joueur. Porte la poussière bleue (composant `BlueDustTrail`, `GetBlueDustTrail()`) ; réglages du niveau via `UPlayerPlacementSettings` (`DA_Entity_Player` > Settings Class). `MoveSoundEvent` = `Audio.Player.Footstep` dans le BP. Poussière bleue : prototype validé par les GD (27/11/2026). Feedback « déplacement refusé » (11/12/2026) : `PlayRefusedShake` / `StopRefusedShake`, va-et-vient amorti de l'acteur vers la case visée (visuel seul, l'occupation ne change pas), réglages `Refused Shake *` (`Board|Feedback`). Feedback « aspiré » (13/12/2026) : `StartAspirationLean` / `StopAspirationLean`, penche vers la Créature par à-coups (rotation visuelle seule), réglages `Aspiration Lean *`. Feedback « défaite » (13/12/2026, comme Hitman GO) : `PlayDefeatFall`, le pion bascule et tombe à plat sur le bord de sa base (puis plus aucun feedback ne le bouge), réglages `Defeat Fall *` |
| `ACreaturePawn` | `Entities/Creature/CreaturePawn.h` | `BP_WormPawn` | La Créature (le Ver) : trajet, détection, poursuite, réapparition (réglages : `DA_Entity_Creature`). Corps visible (spline + piques, désagrégation) : `UCreatureBodyComponent`, voir `Entities/Creature/CLAUDE.md` (07/12/2026). Prototype |

**Objets** : `UBoardItem` est une base abstraite vide. Aucun objet concret. Le layout peut contenir des objets (`FBoardCell::Items`, type `UBoardItemType`), mais rien ne les utilise en jeu : ramassage non implémenté, `PendingItem` jamais renseigné.

**Data Assets de définition** (types de cases / d'entités / d'objets) : `Content/Data/Nodes/` (`DA_Node_Floor`, `DA_Node_Exit`, `DA_Node_Start`, `DA_Node`), `Content/Data/Entities/` (`DA_Entity_Player`). Aucun type d'objet pour l'instant (`Content/Data/Items/` le moment venu). Voir `/Source/PlagueTaleGOEditor/CLAUDE.md`.

**États**
| État | Statut |
|---|---|
| `UStartState` | Finit immédiatement (plus tard : intro, caméra) |
| `UPlayerMoveState` | Implémenté : attend un clic sur une case voisine, puis la fin du déplacement. Allume en néon les liens vers les cases accessibles (`Enter`), les éteint au début du déplacement et dans `Exit` (11/12/2026, prototype). **Désactivé pour le moment** : `BP_Board` > `Show Reachable Links` (décoché par défaut). Clic refusé (case non voisine, sans lien, bloquée, occupée) : le pion fait un va-et-vient vers elle. Pour ça, le controller soumet aussi les clics sur les cases non jouables pendant le tour du joueur (refusés, puis glisser caméra comme avant) |
| `UItemUseState` | Implémenté : le joueur choisit la direction d'un objet directionnel (clic sur une case de cette direction), puis effet + feedback de l'objet. L'aperçu des directions est délégué à l'objet (artefact de lumière : rayons doux au lieu de cases jaunes, 11/12/2026, prototype) |
| `UEnemyTurnState` | Implémenté : lance le tour de toutes les Créatures en même temps, finit quand toutes ont fini. Défaite ensuite si `IsPlayerCaught()` (tête d'une Créature sur la case du joueur). Être détecté (joueur ou trace) ne fait pas perdre : la Créature passe en Chase jusqu'à sa mort |
| `UVictoryState` | Terminal : log, son, niveau marqué terminé (`UBoardLevelFlowSubsystem`) ; écran de fin affiché par `ABoardHUD` (29/11/2026) |
| `UDefeatState` | Terminal : log, son, chute du pion du joueur dans le sens de la Créature qui l'attrape (`APlayerPawn::PlayDefeatFall`, visuel, 13/12/2026), relance automatique du niveau après `Defeat Restart Delay` (Project Settings > Board Levels) ; bouton Pause caché par `ABoardHUD`. Pas d'écran de défaite (11/12/2026, `Progression/CLAUDE.md`) |
