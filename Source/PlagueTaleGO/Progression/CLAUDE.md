# Source/PlagueTaleGO/Progression (+ UI/) — Enchaînement des niveaux et écran de fin

> Lire d'abord `/CLAUDE.md` (racine) puis `/Source/PlagueTaleGO/CLAUDE.md` (normes C++).
> Ce fichier couvre l'enchaînement niveau → niveau, la progression sauvegardée et l'écran de fin de niveau (`UI/`).
> Le passage menu → niveau (feature menu) n'est pas encore fait : voir § 6 et § 10. Branche : `feature/LevelTransitionMenu`.

## 1. Fonctionnement (inspiré de Hitman GO)

- Les niveaux sont joués dans l'ordre d'une **séquence** (`DA_LevelSequence`, liste plate, pas de chapitres pour l'instant).
- À la victoire, après un court délai, l'**écran de fin** apparaît par-dessus le plateau :
  - zone d'infos : « Level 2 / 5 - Name » (plus tard : objectifs façon Hitman GO) ;
  - **Restart** : recharge le niveau ; **Next** : niveau suivant de la séquence, **caché** au dernier niveau et sur une
    map hors séquence ; **Menu** : **visible mais désactivé** tant qu'aucune map de menu n'est réglée.
- Tout changement de niveau passe par un **fondu au noir**, et chaque niveau commence par un fondu depuis le noir.
- Un niveau gagné est **sauvegardé** comme terminé (servira au menu : déblocage, coches).
- La défaite n'affiche rien pour l'instant (pas encore atteignable en jeu) : recette au § 6.

## 2. Fichiers

```
Progression/
  BoardLevelSequence.h/.cpp       UBoardLevelSequence (Data Asset) : liste ordonnée de FBoardLevelEntry { Level, DisplayName },
                                  validation (map vide, doublon)
  BoardLevelSettings.h/.cpp       UBoardLevelSettings : Project Settings > Game > Board Levels (séquence, map du menu, fondu)
  BoardProgressSaveGame.h         UBoardProgressSaveGame : niveaux terminés (slot « BoardProgress »)
  BoardLevelFlowSubsystem.h/.cpp  UBoardLevelFlowSubsystem (Game Instance) : niveau courant, changements de niveau, fondu, sauvegarde
  LevelFlowCommands.cpp           Commandes console LevelFlow.* (hors Shipping)
UI/
  BoardHUD.h/.cpp                 ABoardHUD (HUD Class de ABoardGameMode) : fondu d'entrée, écran de fin à la victoire
  BoardLevelEndWidget.h/.cpp      UBoardLevelEndWidget : logique des boutons et du texte d'infos (BindWidget)
Hors des dossiers : UVictoryState::Enter (MarkCurrentLevelCompleted), ABoardGameMode (HUDClass par défaut),
  PlagueTaleGO.Build.cs (UMG, Slate, SlateCore), DefaultGame.ini (cuisson de /Game/Data/Levels)
Assets : Content/Data/Levels/DA_LevelSequence, Content/UI/WBP_LevelEnd, Content/Blueprints/UI/BP_BoardHUD
```

## 3. Architecture

```
PlayerMove ─► UVictoryState::Enter ─► UBoardLevelFlowSubsystem::MarkCurrentLevelCompleted (sauvegarde)
     │
     └─ OnStateChanged ─► ABoardHUD (délai LevelEndDelay) ─► CreateWidget(WBP_LevelEnd) ─► AddToViewport
                                                                      │ clic
                         UBoardLevelFlowSubsystem::RestartLevel / OpenNextLevel / OpenMenu
                           fondu au noir (PlayerCameraManager) ─► timer ─► UGameplayStatics::OpenLevel
                                                                      │ nouvelle map
                         PostLoadMapWithWorld (fin du changement) ; ABoardHUD::BeginPlay ─► FadeIn
```

- **Game Instance Subsystem** : la Game Instance vit du lancement à la fermeture du jeu ; ses subsystems survivent aux
  changements de map (les World Subsystems, eux, sont recréés). Équivalent Godot : un autoload.
- **Le HUD observe, il ne décide pas** : il réagit à `OnStateChanged` (aucune transition ajoutée à la machine à états).
- **Widget C++ + WBP** : le C++ porte la logique, le WBP la mise en page. `meta = (BindWidget)` relie un membre C++ au
  widget du WBP **de même nom** ; s'il manque, le WBP ne compile pas. Équivalent Godot : `%NomUnique` + `@onready`.
- **Niveau courant** : retrouvé dans la séquence par le nom de package de la map (`/Game/Levels/L_01`), préfixe PIE retiré.

## 4. Invariants (ne pas casser)

1. **Tout changement de niveau en jeu passe par `UBoardLevelFlowSubsystem`** (`RestartLevel`, `OpenNextLevel`, `OpenMenu`) :
   jamais de `OpenLevel` direct (fondu, protection contre le double changement, futur écran de chargement).
2. **L'ordre des niveaux n'existe que dans `DA_LevelSequence`.** Aucun nom de map en dur dans le code.
3. **L'UI ne décide d'aucune règle de jeu** : `ABoardHUD` observe le GameFlow, le widget appelle le subsystem. La victoire
   reste décidée par `UGameFlowSubsystem::DecideNextState`, la sauvegarde par `UVictoryState`.
4. **La sauvegarde identifie un niveau par son nom de package**, jamais par son index : réordonner la séquence ne casse pas
   la progression (renommer ou déplacer une map, si : elle redevient « non terminée »).

## 5. Configuration (dans l'éditeur)

| Où | Réglage |
|---|---|
| `Content/Data/Levels/DA_LevelSequence` (Data Asset `Board Level Sequence`) | `Levels` : les maps dans l'ordre, `Display Name` en anglais |
| Project Settings > Game > Board Levels | `Level Sequence` = `DA_LevelSequence`, `Menu Level` (vide pour l'instant), `Fade Duration` |
| `Content/UI/WBP_LevelEnd` (parent `BoardLevelEndWidget`) | Boutons nommés `RestartButton`, `MenuButton`, `NextButton` ; texte optionnel `LevelInfoText` |
| `Content/Blueprints/UI/BP_BoardHUD` (parent `BoardHUD`) | `Level End Widget Class` = `WBP_LevelEnd`, `Level End Delay` |
| `BP_BoardGameMode` | `HUD Class` = `BP_BoardHUD` |
| `DefaultGame.ini` | `/Game/Data/Levels` cuit d'office (référencé seulement par les Project Settings, comme `/Game/Audio`) |

## 6. Recettes

**Ajouter un niveau au jeu** (aucun code) : `DA_LevelSequence` > `Levels` > + > choisir la map, `Display Name`. L'ordre
de la liste est l'ordre de jeu. Une map absente de la séquence reste jouable (test) : Next caché, rien de sauvegardé.

**Afficher une nouvelle info sur l'écran de fin** (ex. nombre de coups, objectifs)
1. La donnée vient d'un système de jeu (ex. `UGameFlowSubsystem`) : l'exposer en `BlueprintPure`, jamais la calculer dans le widget.
2. Dans `UBoardLevelEndWidget` : un membre `UPROPERTY(meta = (BindWidgetOptional))` et son remplissage dans `Refresh()`.
3. Dans `WBP_LevelEnd` : ajouter le widget avec ce nom, dans la zone d'infos.

**Écran de défaite** (quand la défaite sera atteignable) : dans `ABoardHUD::HandleGameFlowStateChanged`, réagir aussi à
`UDefeatState` ; donner au widget le résultat (ex. `SetResult(bool bVictory)` appelé avant `AddToViewport`) pour cacher
Next et changer le titre. Ne pas marquer le niveau terminé.

**Brancher le futur menu**
1. Créer la map du menu et la choisir dans Project Settings > Board Levels > `Menu Level` : le bouton Menu s'active seul.
   Référencée seulement par les Project Settings : l'ajouter à *List of maps to include in a packaged build*.
2. Lancer un niveau depuis le menu : ajouter `OpenLevel(int32 LevelIndex)` au subsystem (même `TransitionTo`).
3. Déblocage / coches : `IsLevelCompleted(Index)`, `GetLevelCount()`. Règle de déblocage à faire valider par les GD.
4. `GameDefaultMap` (`DefaultEngine.ini`) : la map de démarrage deviendra le menu.

**Ajouter un champ à la sauvegarde** : un `UPROPERTY()` dans `UBoardProgressSaveGame` (relu vide dans les anciennes
sauvegardes), écrit par le subsystem via `SaveProgress()`.

## 7. Commandes console (PIE, touche ² ; absentes du Shipping)

| Commande | Effet |
|---|---|
| `LevelFlow.Dump` | Log : map courante, index, séquence, niveaux terminés `[x]` |
| `LevelFlow.Next` | Niveau suivant (sans marquer le niveau courant terminé) |
| `LevelFlow.Restart` | Recharge le niveau |
| `LevelFlow.ResetProgress` | Efface les niveaux terminés |

Sauvegarde sur disque : `Saved/SaveGames/BoardProgress.sav` (partagée entre l'éditeur et le PIE).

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

## 9. Pièges UE rencontrés

- **Préfixe PIE** : en PIE, la map jouée est une copie nommée `/Game/Levels/UEDPIE_0_L_01` → `UWorld::RemovePIEPrefix`
  avant de comparer avec la séquence.
- **`OpenLevel` est différé** (chargement à la frame suivante) : la fin du changement est détectée par
  `FCoreUObjectDelegates::PostLoadMapWithWorld`, pas après l'appel.
- **Fondu tenu** : `StartCameraFade(..., bHoldWhenFinished = true)` garde l'écran noir jusqu'au chargement ; le nouveau
  niveau a un nouveau `PlayerCameraManager` (non fondu) → fondu d'entrée lancé dans `ABoardHUD::BeginPlay`. Un flash d'une image au chargement serait à corriger là.
- **Unity build et commandes console** : plusieurs `*Commands.cpp` ont des fonctions de même nom (`DumpCommand`) ; compilés
  dans le même fichier unity, un espace de noms anonyme ne suffit pas → espace de noms nommé (`LevelFlowCommands`).
- **Cuisson** : une map ou un Data Asset référencé seulement depuis un `.ini` n'est pas forcément cuit → `/Game/Data/Levels`
  dans *Directories to Always Cook*. Tester un build packagé ; si une map manque, l'ajouter à *List of maps to include*.
- **BindWidget absent ou mal nommé** : erreur de compilation du WBP (le nom du widget doit être exactement celui du membre C++).
- **`NativeOnInitialized` vs `NativeConstruct`** : le premier n'est appelé qu'une fois (création), le second à chaque
  `AddToViewport` → les `AddDynamic` des boutons vont dans `NativeOnInitialized`.

## 10. Questions ouvertes

- Objectifs par niveau façon Hitman GO (mallette, nombre de coups…) : à définir par les GD.
- Fin de la séquence : que se passe-t-il après le dernier niveau (crédits, retour au menu) ?
- Règle de déblocage des niveaux dans le menu.
- Sons d'UI (clic de bouton, apparition de l'écran) : non validés par les GD.
