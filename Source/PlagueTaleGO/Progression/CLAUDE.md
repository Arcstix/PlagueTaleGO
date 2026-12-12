# Source/PlagueTaleGO/Progression (+ UI/) — Enchaînement des niveaux et écran de fin

> Lire d'abord `/CLAUDE.md` (racine) puis `/Source/PlagueTaleGO/CLAUDE.md` (normes C++).
> Ce fichier couvre l'enchaînement niveau → niveau, la progression sauvegardée et l'écran de fin de niveau (`UI/`).
> Le menu principal (sélection des niveaux, lancement) est documenté dans `MainMenu/CLAUDE.md`.
> Branches : `feature/LevelTransitionMenu`, puis `feature/MainMenu` (lancement depuis le menu, déblocage, fondu audio),
> `feature/level-auto-restart` (relance automatique à la défaite).

## 1. Fonctionnement (inspiré de Hitman GO)

- Les niveaux sont joués dans l'ordre d'une **séquence** (`DA_LevelSequence`, liste plate, pas de chapitres pour l'instant).
- À la victoire, après un court délai, l'**écran de fin** apparaît par-dessus le plateau :
  - zone d'infos : « Level 2 / 5 - Name » (plus tard : objectifs façon Hitman GO) ;
  - **Restart** : recharge le niveau ; **Next** : niveau suivant de la séquence, **caché** au dernier niveau et sur une
    map hors séquence ; **Menu** : ouvre le menu principal **directement sur la sélection des niveaux**, caméra sur le
    niveau quitté (grisé, avec un son de refus, si aucune map de menu n'est réglée).
- Tout changement de niveau passe par un **fondu au noir, image et son**, et chaque niveau (ou le menu) commence par un
  fondu depuis le noir.
- **Animation d'entrée** : en arrivant sur un niveau depuis une autre map (menu, Suivant, Précédent, `LevelFlow.Open`) ou
  au premier chargement (Play en PIE), la caméra part plus large (champ de vision) et se resserre pendant le fondu, avec
  le son `Audio.Game.LevelEntry` ; le joueur ne prend la main qu'à la fin. Pas d'animation à la relance (bouton ou défaite).
- Un niveau gagné est **sauvegardé** comme terminé. **Déblocage séquentiel** : le niveau N est jouable si N-1 est terminé
  (`IsLevelUnlocked`, lu par le menu).
- À la **défaite**, pas d'écran de fin : le niveau se **relance seul** après `Defeat Restart Delay` (1,5 s par défaut), puis
  fondu au noir. Pendant le délai, le bouton Pause est caché (Échap / P refusés) ; **Relancer** reste visible pour passer l'attente.

## 2. Fichiers

```
Progression/
  BoardLevelSequence.h/.cpp       UBoardLevelSequence (Data Asset) : liste ordonnée de FBoardLevelEntry { Level, DisplayName },
                                  validation (map vide, doublon)
  BoardLevelSettings.h/.cpp       UBoardLevelSettings : Project Settings > Game > Board Levels (séquence, map du menu, fondu,
                                  délai de relance après une défaite)
  BoardProgressSaveGame.h         UBoardProgressSaveGame : niveaux terminés (slot « BoardProgress »)
  BoardLevelFlowSubsystem.h/.cpp  UBoardLevelFlowSubsystem (Game Instance) : niveau courant, changements de niveau (dont OpenLevel
                                  depuis le menu), fondu image + son, sauvegarde, déblocage, retour au menu (ConsumeMenuReturn),
                                  nouvelle session sur la map (ConsumeLevelEntry, lu par UStartState),
                                  OnTransitionStarted (l'interface se cache avant le fondu)
  LevelFlowCommands.cpp           Commandes console LevelFlow.* (hors Shipping)
UI/
  BoardHUD.h/.cpp                 ABoardHUD (HUD Class de ABoardGameMode) : fondu d'entrée, écran de fin à la victoire,
                                  interface en jeu et pause (UI/CLAUDE.md)
  BoardLevelEndWidget.h/.cpp      UBoardLevelEndWidget : logique des boutons (UMenuButtonWidget, thème) et du texte d'infos (BindWidget)
Hors des dossiers : UVictoryState::Enter (MarkCurrentLevelCompleted), UDefeatState (relance automatique), ABoardGameMode (HUDClass par défaut),
  PlagueTaleGO.Build.cs (UMG, Slate, SlateCore), DefaultGame.ini (cuisson de /Game/Data/Levels)
Assets : Content/Data/Levels/DA_LevelSequence, Content/UI/HUD/Level/WBP_LevelEnd, Content/Blueprints/UI/BP_BoardHUD
```

## 3. Architecture

```
PlayerMove ─► UVictoryState::Enter ─► UBoardLevelFlowSubsystem::MarkCurrentLevelCompleted (sauvegarde)
     │
     └─ OnStateChanged ─► ABoardHUD (délai LevelEndDelay) ─► CreateWidget(WBP_LevelEnd) ─► AddToViewport
                                                                      │ clic
                         UBoardLevelFlowSubsystem::RestartLevel / OpenNextLevel / OpenMenu   (menu : OpenLevel(Index))
                           fondu au noir image + son (PlayerCameraManager) ─► timer ─► UGameplayStatics::OpenLevel
                                                                      │ nouvelle map
                         PostLoadMapWithWorld (fin du changement, volume rétabli) ; ABoardHUD / AMainMenuHUD::BeginPlay ─► FadeIn
                         UStartState::Enter ─► ConsumeLevelEntry ? ─► ABoardCameraRig::PlayEntryAnimation + son ─► fin ─► Finish

PlayerMove / EnemyTurn ─► UDefeatState::Enter ─► timer DefeatRestartDelay ─► UBoardLevelFlowSubsystem::RestartLevel
     └─ OnStateChanged ─► ABoardHUD : bouton Pause caché, pause refusée (Relancer du HUD = passer le délai)

Tout changement accepté (TransitionTo) ─► OnTransitionStarted ─► ABoardHUD::PrepareLevelExit (pause fermée, interface cachée)
```

- **Game Instance Subsystem** : la Game Instance vit du lancement à la fermeture du jeu ; ses subsystems survivent aux
  changements de map (les World Subsystems, eux, sont recréés). Équivalent Godot : un autoload.
- **Le HUD observe, il ne décide pas** : il réagit à `OnStateChanged` (aucune transition ajoutée à la machine à états).
- **Widget C++ + WBP** : le C++ porte la logique, le WBP la mise en page. `meta = (BindWidget)` relie un membre C++ au
  widget du WBP **de même nom** ; s'il manque, le WBP ne compile pas. Équivalent Godot : `%NomUnique` + `@onready`.
- **Niveau courant** : retrouvé dans la séquence par le nom de package de la map (`/Game/Levels/L_01`), préfixe PIE retiré.
- **Fondu audio** : `StartCameraFade(…, bShouldFadeAudio = true)` fait suivre au volume général l'opacité du fondu
  (volume « transient » de l'appareil audio). Il survit au changement de map : `HandlePostLoadMap` le remet à 1, le fondu
  d'entrée le reprend à l'image suivante.
- **Nouvelle session ou relance** : `TransitionTo` mémorise si la map cible diffère de la map courante (`bLevelEntryPending`,
  vrai au lancement du jeu). `UStartState` le lit une seule fois (`ConsumeLevelEntry`) : animation d'entrée, ou partie
  lancée directement à la relance. L'animation est une étape de la machine à états (l'état Start attend sa fin), pas de l'UI.
- **Retour au menu** : `OpenMenu` mémorise le niveau quitté ; le menu le lit une seule fois (`ConsumeMenuReturn`) pour
  s'ouvrir sur la sélection. Une ouverture directe de la map du menu repart sur l'écran titre.
- **Interface et fondu** : le fondu de caméra (`StartCameraFade`) est dessiné SOUS les widgets UMG. Le subsystem ajoute donc au
  viewport une image Slate plein écran, au-dessus de tout widget (ZOrder 10000), qui recopie à chaque image la couleur et
  l'opacité du fondu de caméra du joueur, et reste noire pendant le chargement. Tout fondu (changement de niveau, écrans du
  menu principal) recouvre ainsi l'interface sans toucher à l'opacité des widgets ; le son suit toujours le fondu de caméra.
  Widget Slate brut et non UMG : il n'est pas retiré du viewport au changement de map. Équivalent Godot : un `CanvasLayer`
  de layer élevé dans un autoload.
  `ABoardHUD` écoute aussi `OnTransitionStarted` pour fermer la pause et cacher l'interface en jeu, quelle que soit l'origine
  du changement (bouton, relance après défaite, commande console).
  `TransitionTo` sort de toute façon de la pause (sinon son timer ne se déclencherait jamais).
- **Relance après défaite = règle de jeu** : portée par `UDefeatState` (timer du monde, donc figé en pause), pas par le HUD.
  Équivalent Godot : `await get_tree().create_timer(delay).timeout` dans l'état, pas dans la scène d'UI.

## 4. Invariants (ne pas casser)

1. **Tout changement de niveau en jeu passe par `UBoardLevelFlowSubsystem`** (`RestartLevel`, `OpenNextLevel`, `OpenMenu`, `OpenLevel`) :
   jamais de `OpenLevel` direct (fondu, protection contre le double changement, futur écran de chargement).
2. **L'ordre des niveaux n'existe que dans `DA_LevelSequence`.** Aucun nom de map en dur dans le code.
3. **L'UI ne décide d'aucune règle de jeu** : `ABoardHUD` observe le GameFlow, le widget appelle le subsystem. La victoire
   reste décidée par `UGameFlowSubsystem::DecideNextState`, la sauvegarde par `UVictoryState`.
4. **La sauvegarde identifie un niveau par son nom de package**, jamais par son index : réordonner la séquence ne casse pas
   la progression (renommer ou déplacer une map, si : elle redevient « non terminée »).
5. **Deux maps se comparent uniquement par `UBoardLevelSequence::GetPackageName`** (préfixe PIE retiré, § 9).
6. **La règle de déblocage n'existe que dans `IsLevelUnlocked`.**

## 5. Configuration (dans l'éditeur)

| Où | Réglage |
|---|---|
| `Content/Data/Levels/DA_LevelSequence` (Data Asset `Board Level Sequence`) | `Levels` : les maps dans l'ordre, `Display Name` en anglais |
| Project Settings > Game > Board Levels | `Level Sequence` = `DA_LevelSequence`, `Menu Level` = `L_MainMenu`, `Fade Duration` (image et son), `Defeat Restart Delay` (avant le fondu, 0 = immédiat) |
| `Content/UI/HUD/Level/WBP_LevelEnd` (parent `BoardLevelEndWidget`) | `RestartButton`, `MenuButton`, `NextButton` = des **`WBP_MenuButton` / `WBP_MenuIconButton`** (style, libellé et sons sur l'instance) ; texte optionnel `LevelInfoText` (Board Text conseillé) ; animation d'apparition optionnelle `ShowAnim` (`UI/CLAUDE.md` § 3) |
| `Content/Blueprints/UI/BP_BoardHUD` (parent `BoardHUD`) | `Level End Widget Class` = `WBP_LevelEnd`, `Level End Delay` |
| `BP_BoardGameMode` | `HUD Class` = `BP_BoardHUD` |
| `Content/Blueprints/BP_BoardCameraRig` (ou l'instance du niveau) | *Camera › Entry* : `Entry FOV Offset` (degrés ajoutés au départ), `Entry Duration` (0 = pas d'animation), `Entry Ease Exponent`, `Entry Fade Duration` (case Override : fondu depuis le noir de l'animation, sinon `Fade Duration`), `Entry Fade Audio` (décoché : seule l'image fond, tout le son du niveau démarre à plein volume) |
| `DefaultGame.ini` | `/Game/Data/Levels` cuit d'office (référencé seulement par les Project Settings, comme `/Game/Audio`) |

## 6. Recettes

**Ajouter un niveau au jeu** (aucun code) : `DA_LevelSequence` > `Levels` > + > choisir la map, `Display Name`. L'ordre
de la liste est l'ordre de jeu. Une map absente de la séquence reste jouable (test) : Next caché, rien de sauvegardé.

**Afficher une nouvelle info sur l'écran de fin** (ex. nombre de coups, objectifs)
1. La donnée vient d'un système de jeu (ex. `UGameFlowSubsystem`) : l'exposer en `BlueprintPure`, jamais la calculer dans le widget.
2. Dans `UBoardLevelEndWidget` : un membre `UPROPERTY(meta = (BindWidgetOptional))` et son remplissage dans `Refresh()`.
3. Dans `WBP_LevelEnd` : ajouter le widget avec ce nom, dans la zone d'infos.

**Écran de défaite** : abandonné au profit de la relance automatique (11/12/2026). S'il revient : retirer le timer de
`UDefeatState`, puis dans `ABoardHUD::HandleGameFlowStateChanged` afficher l'écran de fin à la défaite avec le résultat
(ex. `SetResult(bool bVictory)` avant `AddToViewport`) pour cacher Next et changer le titre. Ne pas marquer le niveau terminé.

**Régler l'animation d'entrée** (aucun code) : `BP_BoardCameraRig` > *Camera › Entry* pour tous les niveaux, ou l'instance du
rig dans un niveau pour celui-ci. `Entry Fade Duration` (case cochée) remplace la durée du fondu d'entrée pour l'animation
seulement ; `Entry Fade Audio` décoché garde le son à plein volume (`FadeIn(…, bFadeAudio = false)`). `UStartState` relance
alors `FadeIn` avec ces réglages dans la même image que celui de `ABoardHUD::BeginPlay`. Son : entrée `Audio.Game.LevelEntry` de `DA_AudioLibrary`. Autre élément à animer à
l'entrée (UI, décor) : le lancer depuis `UStartState::TryPlayLevelEntry` et ne faire finir l'état qu'une fois tout terminé.

**Réagir à un changement de niveau** (cacher un widget, couper un son…) : s'abonner à
`UBoardLevelFlowSubsystem::OnTransitionStarted` dans `BeginPlay`, se désabonner dans `EndPlay` (le subsystem survit à la map).

**Rendre un niveau sélectionnable dans le menu** : en plus de la séquence, poser sa zone dans `L_MainMenu`
(`MainMenu/CLAUDE.md`, recette « Ajouter un niveau au menu »).

**Durée de fondu propre à une transition** : `OpenLevel(Index, FadeDurationOverride)` ; `TransitionTo` accepte la même
surcharge (≥ 0 remplace `Fade Duration`). Pour Restart / Next / Menu, ajouter le paramètre à la fonction publique concernée.

**Ajouter un champ à la sauvegarde** : un `UPROPERTY()` dans `UBoardProgressSaveGame` (relu vide dans les anciennes
sauvegardes), écrit par le subsystem via `SaveProgress()`.

## 7. Commandes console (PIE, touche ² ; absentes du Shipping)

| Commande | Effet |
|---|---|
| `LevelFlow.Dump` | Log : map courante, index, séquence, niveaux terminés `[x]` |
| `LevelFlow.Next` | Niveau suivant (sans marquer le niveau courant terminé) |
| `LevelFlow.Restart` | Recharge le niveau |
| `LevelFlow.ResetProgress` | Efface les niveaux terminés |
| `LevelFlow.SetCompleted N [0\|1]` | Marque le niveau N terminé (défaut) ou non terminé, sans y jouer |
| `LevelFlow.Open N` | Lance le niveau N de la séquence (à partir de 1), même verrouillé |
| `LevelFlow.Menu` | Ouvre le menu sur la sélection des niveaux, comme le bouton Menu |

Sauvegarde sur disque : `Saved/SaveGames/BoardProgress.sav` (partagée entre l'éditeur et le PIE). Le menu lit l'état
des niveaux à son ouverture : après une commande de progression, `LevelFlow.Menu`.

## 8. Journal des décisions

| Date | Décision | Raison |
|---|---|---|
| 29/11/2026 | Ordre des niveaux : Data Asset liste plate choisi dans les Project Settings (pas de chapitres) | Modèle Hitman GO, réutilisable par le menu ; chapitres ajoutables plus tard |
| 29/11/2026 | Restart = rechargement de la map (`OpenLevel`) | Pratique standard (Hitman GO aussi) ; une remise à zéro sur place obligerait à réinitialiser chaque subsystem |
| 29/11/2026 | Game Instance Subsystem pour les changements de niveau | Survit au changement de map (fondu, sauvegarde, futur écran de chargement) |
| 29/11/2026 | UMG simple, pas CommonUI | Desktop à la souris ; CommonUI n'apporte que la manette et la pile de menus |
| 29/11/2026 | `AHUD` qui observe `OnStateChanged` | Couche d'affichage standard d'UE ; la machine à états reste inchangée |
| 29/11/2026 | Next caché au dernier niveau ; Menu visible mais désactivé tant que le menu n'existe pas | Choix de l'équipe |
| 29/11/2026 | Fondu au noir à chaque changement + sauvegarde des niveaux terminés dès maintenant | Choix de l'équipe |
| 29/11/2026 | Zone d'infos = « Level N / Total - Name » en attendant les objectifs | Choix de l'équipe |
| 30/11/2026 | Déblocage séquentiel (`IsLevelUnlocked`) | Choix de l'équipe (modèle Hitman GO) |
| 30/11/2026 | Bouton Menu → menu ouvert sur la sélection, centré sur le niveau quitté (`ConsumeMenuReturn`) | Choix de l'équipe (modèle Hitman GO) |
| 30/11/2026 | Fondu audio à chaque changement de niveau (`bShouldFadeAudio`, natif) | Choix de l'équipe ; aucun asset (Sound Mix) à maintenir |
| 30/11/2026 | Map de démarrage = `L_MainMenu` | Le jeu s'ouvre sur le menu |
| 08/12/2026 | Boutons de l'écran de fin = `UMenuButtonWidget` ; Menu indisponible (grisé, son de refus) au lieu de désactivé ; un seul choix (`bChoiceMade` + écran non cliquable) | Thème UI (`UI/Theme/CLAUDE.md`) : mêmes styles, sons et animations que les menus |
| 11/12/2026 | Défaite = relance automatique après `Defeat Restart Delay` (global, 1,5 s, toujours actif), pas d'écran de défaite ; timer dans `UDefeatState` | Modèle Hitman GO ; une règle de jeu reste hors de l'UI |
| 11/12/2026 | Pendant le délai : bouton Pause caché (`Hidden`, la mise en page ne bouge pas), Relancer visible pour passer | Choix de l'équipe |
| 11/12/2026 | `OnTransitionStarted` : le HUD se cache à tout changement de niveau (plus d'appel à `PrepareLevelExit` dans chaque `Request*`) | La relance auto ne passe pas par le HUD ; couvre aussi les commandes console |
| 11/12/2026 | Fondu au-dessus de l'interface : image Slate qui recopie le fondu de caméra (`EnsureFadeOverlay`), plutôt que remplacer le fondu de caméra | L'interface (écran de fin, écrans du menu) restait visible pendant le fondu ; garde le fondu audio natif et couvre aussi les fondus du menu principal sans les modifier |
| 11/12/2026 | Écran de fin = `UMenuScreenWidget`, affiché par `ShowScreen` | Animation d'apparition `ShowAnim` comme les autres écrans |
| 11/12/2026 | Animation d'entrée : zoom par le champ de vision (FOV) du `ABoardCameraRig`, en même temps que le fondu, entrées bloquées (plateau et caméra) jusqu'à la fin ; jouée par `UStartState` | Choix de l'équipe ; l'état Start était prévu pour l'intro (modèle Hitman GO) |
| 11/12/2026 | « Nouvelle session » = map cible différente de la map courante, ou premier chargement (`ConsumeLevelEntry`) | Exclut la relance (bouton, défaite) sans cas particulier ; le Play direct en PIE montre l'animation |
| 11/12/2026 | Durée du fondu d'entrée propre à l'animation (`Entry Fade Duration` sur le rig, case Override) ; relance et menu gardent `Fade Duration` | Choix de l'équipe |
| 12/12/2026 | Fondu audio de l'animation désactivable (`Entry Fade Audio`, paramètre `bFadeAudio` de `FadeIn`) ; le volume général est remis à 1 quand il est désactivé | Le son d'entrée perdait son début. Le fondu audio agit sur tout le son : pas d'exception par son sans Sound Mix (décision audio du 30/11) |

## 9. Pièges UE rencontrés

- **Préfixe PIE** : en PIE, la map jouée est une copie nommée `/Game/Levels/UEDPIE_0_L_01` → `UWorld::RemovePIEPrefix`
  avant de comparer avec la séquence. **Les références vers une map déjà jouée pendant la session PIE** (ex. zones du menu)
  pointent aussi vers cette copie → `UBoardLevelSequence::GetPackageName` retire le préfixe partout.
- **Fondu audio et changement de map** : le volume général baissé par `bShouldFadeAudio` appartient à l'appareil audio et
  survit au changement de map → remis à 1 dans `HandlePostLoadMap` (une map sans fondu d'entrée resterait muette).
- **`OpenLevel` est différé** (chargement à la frame suivante) : la fin du changement est détectée par
  `FCoreUObjectDelegates::PostLoadMapWithWorld`, pas après l'appel.
- **Fondu tenu** : `StartCameraFade(..., bHoldWhenFinished = true)` garde l'écran noir jusqu'au chargement ; le nouveau
  niveau a un nouveau `PlayerCameraManager` (non fondu) → fondu d'entrée lancé dans `ABoardHUD::BeginPlay`. Entre les deux,
  l'image de fondu reste noire tant que `bIsTransitioning` est vrai (pas de flash au chargement).
- **Unity build et commandes console** : plusieurs `*Commands.cpp` ont des fonctions de même nom (`DumpCommand`) ; compilés
  dans le même fichier unity, un espace de noms anonyme ne suffit pas → espace de noms nommé (`LevelFlowCommands`).
- **Cuisson** : une map ou un Data Asset référencé seulement depuis un `.ini` n'est pas forcément cuit → `/Game/Data/Levels`
  dans *Directories to Always Cook*. Tester un build packagé ; si une map manque, l'ajouter à *List of maps to include*.
- **BindWidget absent ou mal nommé** : erreur de compilation du WBP (le nom du widget doit être exactement celui du membre C++).
- **Premières images après un chargement** : leur `DeltaTime` peut être long (jusqu'à 0,4 s, limite des World Settings) et
  sauterait le début d'une animation lancée au démarrage → chaque pas de l'animation d'entrée est limité à 1/30 s (`ABoardCameraRig::TickEntryAnimation`).
- **Pause et timers** : un monde en pause (`SetPause`) ne fait plus avancer ses timers → `TransitionTo` appelle
  `SetGamePaused(false)` avant de lancer le fondu.
- **`NativeOnInitialized` vs `NativeConstruct`** : le premier n'est appelé qu'une fois (création), le second à chaque
  `AddToViewport` → les `AddDynamic` des boutons vont dans `NativeOnInitialized`.

## 10. Questions ouvertes

- Objectifs par niveau façon Hitman GO (mallette, nombre de coups…) : à définir par les GD.
- Fin de la séquence : que se passe-t-il après le dernier niveau (crédits, retour au menu) ?
- Son d'apparition de l'écran de fin : non branché (les boutons ont ceux de `UMenuButtonWidget` depuis le 08/12/2026).
