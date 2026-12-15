# Source/PlagueTaleGO/Audio — Système audio

> Lire d'abord `/CLAUDE.md` (racine) puis `/Source/PlagueTaleGO/CLAUDE.md` (normes C++).
> Ce fichier couvre l'architecture, les invariants, les recettes et le **registre des événements sonores**.
> **Guide tout public (intégrer un son sans code)** : document partagé « Guide audio — Plague Tale GO »
> (https://claude.ai/artifact/KmwHnSM7EVKp6SkPsw19jZ). À tenir à jour quand un geste, un réglage ou un événement change.
> Branche de développement : `feature/AudioManager`.

## 1. Principe

Le code ne référence **jamais** un son : il annonce un **événement sonore** (Gameplay Tag `Audio.*`) à
`UBoardAudioSubsystem`, qui trouve le son à jouer :

```
Code (moment du jeu) ──► UBoardAudioSubsystem::Play*/StartLoop*(Tag, [Position], [Contexte])
                              │
                              ├─ 1. Contexte->SoundOverrides[Tag]   (type de case / pion / objet, si passé par le code)
                              ├─ 2. DA_AudioLibrary.Sounds[Tag]     (bibliothèque, Project Settings > Game > Board Audio)
                              └─ 3. sinon : warning [Audio] une fois par tag, silence
                              ▼
                     UGameplayStatics (PlaySound2D / PlaySoundAtLocation / SpawnSound*)
```

Le moteur fait le reste, réglé sur les assets : limite de sons simultanés (Sound Concurrency), catégories
de volume (Sound Class), atténuation et spatialisation (Sound Attenuation), recyclage des composants audio.
Équivalent Godot : l'autoload `AudioManager` + l'enum `SOUND_EFFECT_TYPE`, sans la gestion manuelle des players.

## 2. Fichiers

```
AudioTags.h/.cpp          Tags natifs Audio.* (un tag = un événement sonore)
BoardSoundEntry.h/.cpp    FBoardSoundEntry : sons (tirage au hasard), volume, hauteur ± aléatoire, atténuation, concurrency
BoardAudioLibrary.h/.cpp  UBoardAudioLibrary (Data Asset) : TMap tag → entrée, atténuation 3D par défaut
BoardAudioSettings.h/.cpp UBoardAudioSettings (UDeveloperSettings) : bibliothèque utilisée, canaux de volume (FBoardVolumeChannel)
BoardAudioSubsystem.h/.cpp UBoardAudioSubsystem (UWorldSubsystem, Game/PIE) : seul lecteur de sons, applique les volumes du joueur
BoardAudioCommands.cpp    Commandes console BoardAudio.* (hors Shipping)
```

Hors de ce dossier : `UBoardGameUserSettings` (volumes sauvegardés, `Settings/`), `UBoardDefinition::SoundOverrides` (sons propres à un type), `ABoardPawn::MoveSoundEvent`
(son de déplacement réglé dans le BP), `ABoardPawn::EntityType` et `UBoardItem::ItemType` (contextes audio).

## 3. Invariants (ne pas casser)

1. **Un son de gameplay passe toujours par `UBoardAudioSubsystem`**, avec un tag `Audio.*`. Jamais de
   `UGameplayStatics::PlaySound*` ni de `USoundBase*` en dur dans une classe de gameplay.
2. **Son court → `PlaySound2D` / `PlaySoundAtLocation`. Boucle → `StartLoop*`**, garder le composant renvoyé dans
   un `UPROPERTY()` et l'arrêter avec `StopLoop`. `Play*` refuse un son en boucle (il ne pourrait jamais être arrêté).
3. **La Sound Class et le bouclage sont des propriétés de l'asset son**, pas du code ni de l'entrée.
   Sound Class par défaut : `SC_SFX` (Project Settings > Audio > Default Sound Class).
4. **Aucun son ne survit à un changement de niveau** (World Subsystem). Pas de musique continue entre niveaux.
5. **Le décor sonore d'un niveau** (ambiance, feu de cheminée) = acteur **Ambient Sound** posé dans le niveau,
   sans code ni tag. Il ne s'arrête pas à la victoire / défaite.
6. **Un son manquant n'est jamais une erreur** : warning `[Audio]` une seule fois par tag, le jeu continue.
   On peut donc brancher un événement avant que son son existe.
7. **Un événement qui varie selon le contenu reçoit son contexte du code** (dernier paramètre). Sans contexte,
   les `SoundOverrides` des Data Assets sont ignorés pour cet événement : le préciser dans le registre (§ 5).
8. **Les volumes du joueur passent uniquement par `UBoardAudioSubsystem::Get/SetChannelVolume`** ; un canal = une entrée de
   Project Settings > Board Audio > `Volume Channels` (son `Id` est sa clé de sauvegarde, ne pas le renommer).

## 4. Recettes

**Ajouter un événement sonore** (code)
1. Déclarer le tag dans `AudioTags.h` (`UE_DECLARE_GAMEPLAY_TAG_EXTERN`) et le définir dans `AudioTags.cpp`
   (`UE_DEFINE_GAMEPLAY_TAG_COMMENT`, nom `Audio.<Domaine>.<Nom>`).
2. Le déclencher là où l'événement a lieu :
   ```cpp
   #include "PlagueTaleGO/Audio/AudioTags.h"
   #include "PlagueTaleGO/Audio/BoardAudioSubsystem.h"

   if (UBoardAudioSubsystem* Audio = UBoardAudioSubsystem::Get(this))
   {
       Audio->PlaySoundAtLocation(AudioTags::Xxx, Node->GetActorLocation(), Item->GetItemType());  // contexte optionnel
   }
   ```
   Contexte : `Node->GetNodeType()`, `Pawn->GetEntityType()`, `Item->GetItemType()` (inclure le header du type :
   la conversion vers `UBoardDefinition*` exige la classe complète).
3. L'ajouter au registre (§ 5) et à la liste du guide partagé.

**Son de déplacement d'un pion** (aucun code) : BP du pion > Class Defaults > *Board › Audio* > `Move Sound Event`.
Joué au début de chaque déplacement (`ABoardPawn::BeginMove`), contexte = type de la case de destination.

**Boucle attachée à un pion** (présence d'un ennemi…)
```cpp
// .h : UPROPERTY() TObjectPtr<UAudioComponent> PresenceLoop;
PresenceLoop = Audio->StartLoopAttached(AudioTags::Xxx, GetRootComponent(), GetEntityType());  // BeginPlay
Audio->StopLoop(PresenceLoop, 0.5f);                                                         // quand elle doit cesser
```
La boucle s'arrête seule si le pion est détruit. `EntityType` est renseigné avant `BeginPlay`.

**Boucle 2D partagée** (ambiance commune à plusieurs pions, ex. chasse) : `AcquireSharedLoop2D(Tag, this, Contexte)` quand
le pion veut l'entendre, `ReleaseSharedLoop(Tag, this)` quand il n'en veut plus (et dans `EndPlay`). Une seule boucle par tag,
arrêtée quand plus aucun demandeur ne la garde ; `StopAllLoops` la coupe aussi. Exemple : `ACreaturePawn::UpdateChaseLoop`.

**Faire varier un son selon un type** (aucun code, si l'événement passe un contexte) : Data Asset du type >
*Audio* > `Sound Overrides`. Pas à pas dans le guide partagé.

**Volumes du joueur** (menu des paramètres, `UI/CLAUDE.md`) : Sound Classes `SC_Master` > `SC_Music`, `SC_SFX`,
`SC_Ambience`, `SC_UI`. Canaux réglables = Project Settings > Board Audio > `Volume Channels` (Master, Music, Effects).
`UBoardAudioSubsystem` crée un Sound Mix à chaque niveau (`OnWorldBeginPlay`), y règle chaque canal
(`SetSoundMixClassOverride`, enfants compris) et le retire dans `Deinitialize`. Ajouter un canal : recette de `UI/CLAUDE.md`.
Un son sans Sound Class prend `SC_SFX` (classe par défaut) et suit donc Effets × Général.

**Tester** : commandes console (§ 6).

## 5. Registre des événements sonores

> ⚠️ **Agent : tenir ce tableau à jour dans le même changement que le code** (ajout, déplacement, suppression d'un
> événement), puis la liste du guide partagé. Les événements ne sont pas figés : indiquer le statut.

État au 15/12/2026 (Créature : `Preparing` ajouté, `DustInhaled` retiré ; branche `feature/sound-design`) :

| Tag | Déclencheur | Nature | Contexte (varie selon) | Statut |
|---|---|---|---|---|
| `Audio.Player.Footstep` | `ABoardPawn::BeginMove` via `MoveSoundEvent` (réglé dans `BP_PlayerPawn`) | 3D, court | Type de la case de destination | Branché, prototype |
| `Audio.Game.Victory` | `UVictoryState::Enter`, après `StopAllLoops` | 2D, court | — | Branché |
| `Audio.Game.Defeat` | `UDefeatState::Enter`, après `StopAllLoops` | 2D, court | — | Branché (joueur attrapé : tête d'une Créature sur sa case) |
| `Audio.UI.HoverNode` | `UGameFlowSubsystem::PlayHoverSound` (survol d'une case **cliquable** dans l'état courant, sans objet) | 2D, court | Type de la case survolée | Branché |
| `Audio.UI.HoverItem` | `UGameFlowSubsystem::PlayHoverSound` (survol d'une case cliquable qui donne un objet ; remplace `HoverNode`) | 2D, court | Type de l'objet (`UBoardSubsystem::GetItemTypeAt`) | Branché |
| `Audio.Item.Use` | `UItemUseState::PlayUseSound` (début de `ApplyToNodes`, sur la case du joueur) | 3D, court | Type de l'objet | Branché |
| `Audio.Item.Pickup` | `UGameFlowSubsystem::TryPickUpItem` (fin du déplacement sur une case qui donne un objet, sur cette case) | 3D, court | Type de l'objet | Branché, sans son |
| `Audio.UI.ClickDenied` | `ABoardPlayerController::TryPlayDeniedClickSound` : relâchement d'un clic sur une case non jouable, appuyée quand `CanPlayerAct()`, curseur déplacé de moins de `DeniedClickMaxDistance` px (réglé dans le BP du controller, 8 par défaut) | 2D, court | Type de la case cliquée | Branché, sans son |
| `Audio.Creature.Spawn` | `ACreaturePawn::Spawn` (réapparition sur son trou ; rien au début du niveau, elle y est déjà) | 3D, court | Type de la Créature | Branché, sans son |
| `Audio.Creature.Move` | `ABoardPawn::BeginMove` via `MoveSoundEvent` (**à régler dans `BP_WormPawn`**) | 3D, court | Type de la case de destination | À régler dans le BP |
| `Audio.Creature.Preparing` | `ACreaturePawn::SetPreparingLoop`, appelée par `Show/HideUpcomingDetectionZone` : tour d'alerte avant une détection (zone qui clignote, vignette), jusqu'au début de la détection. Coupée aussi si elle est retirée ou réapparaît, et en fin de partie | 3D, **boucle** attachée (asset en boucle) | Type de la Créature | Branché, sans son |
| `Audio.Creature.Inhale` | `ACreaturePawn::Detect`, juste après la fin de `Preparing` (fondu 0,15 s), poussière trouvée ou non | 3D, court | Type de la Créature | Branché, sans son |
| `Audio.Creature.Detected` | `ACreaturePawn::FinishDetecting` (début de la chasse : joueur ou trace trouvé) | 2D, court | Type de la Créature | Branché, sans son |
| `Audio.Creature.ChaseLoop` | `ACreaturePawn::UpdateChaseLoop` : boucle partagée, tant qu'au moins une Créature est active et en Chase. Coupée à sa mort / son retrait et en fin de partie | 2D, **boucle** (asset en boucle) | Type de la première Créature qui chasse | Branché, sans son |
| `Audio.Menu.ButtonHover` | `UMenuNavigableWidget` : un bouton ou une option devient surligné (survol souris ou sélection clavier). Réglable par instance (`Hover Sound`) | 2D, court | — | Branché |
| `Audio.Menu.ButtonClick` | `UMenuButtonWidget::Press` (clic ou Entrée). Réglable par instance (`Click Sound`), vidé sur les boutons dont l'action joue déjà un son | 2D, court | — | Branché |
| `Audio.Menu.Denied` | `UMenuNavigableWidget` indisponible (`Denied Sound` : bouton grisé, option à sa limite ou grisée) ; `UMainMenuSubsystem` : niveau verrouillé | 2D, court | — | Branché |
| `Audio.Menu.Start` | `UMainMenuSubsystem::RequestStart` (titre → sélection, début du fondu) | 2D, court | — | Branché |
| `Audio.Menu.Back` | `UMainMenuSubsystem::RequestBack` (sélection → titre, début du fondu) | 2D, court | — | Branché |
| `Audio.Menu.RailStep` | `UMainMenuSubsystem::SelectNode` (la caméra du rail part vers un autre niveau : molette, flèches, clavier, fin de glisser) | 2D, court | — | Branché |
| `Audio.Menu.LevelHover` | `UMainMenuSubsystem::SetHoveredLevelNode` (la souris entre sur la zone d'un niveau, écran de sélection) | 2D, court | — | Branché |
| `Audio.Menu.LevelFocus` | `UMainMenuSubsystem::RequestFocusSelectedLevel` (rapprochement) | 2D, court | — | Branché |
| `Audio.Menu.LevelUnfocus` | `UMainMenuSubsystem::RequestBack` (retour sur le rail) | 2D, court | — | Branché |
| `Audio.Menu.LevelLaunch` | `UMainMenuSubsystem::RequestLaunchFocusedLevel` (début du fondu, le son baisse avec lui) | 2D, court | — | Branché |
| `Audio.Menu.OptionChange` | `UMenuOptionWidget`, `UMenuSliderWidget` (à chaque pas, clavier ou glisser), `UMenuComboBoxWidget` : la valeur d'une ligne des paramètres change. Réglable par instance (`Change Sound`) | 2D, court | — | Branché, sans son |
| `Audio.Menu.PauseOpen` | `ABoardHUD::OpenPauseMenu` (joué juste avant la mise en pause) | 2D, court | — | Branché, sans son |
| `Audio.Menu.PauseClose` | `ABoardHUD::ClosePauseMenu` (retour au jeu ; pas joué en quittant le niveau depuis la pause) | 2D, court | — | Branché, sans son |

Musique du menu : acteur Ambient Sound posé dans `L_MainMenu` (aucun tag). Les fondus internes du menu (titre ↔ sélection)
ne touchent pas au son ; les changements de niveau le font baisser avec l'image (`Progression/CLAUDE.md`).

Le survol ne joue rien au changement vers une case non cliquable ni quand le joueur ne peut pas agir (`UpdateHover` du
controller n'envoie que les changements de case, et seulement si `CanPlayerAct()`). Pendant le choix d'un objet, passer
d'une case jaune à une autre de la même direction rejoue le son.

**Propositions, non validées par les GD** (ne pas implémenter sans leur accord) : présence du ver (boucle 3D attachée, type de pion).

## 6. Commandes console

En PIE, console du jeu (touche **²** en AZERTY). Absentes du build Shipping.

| Commande | Effet |
|---|---|
| `BoardAudio.Play <Tag> [3D] [Loop]` | Joue un événement : 2D par défaut, `3D` sur le pion joueur, `Loop` avec `StartLoop*` |
| `BoardAudio.StopLoops` | Arrête toutes les boucles lancées par le subsystem (fondu 0,5 s) |

## 7. Configuration du projet (faite une fois)

| Où | Réglage |
|---|---|
| Project Settings > Game > Board Audio | `Library` = `/Game/Data/Audio/DA_AudioLibrary` ; `Volume Channels` = Master (`SC_Master`), Music (`SC_Music`), Effects (`SC_SFX`) |
| `DefaultEngine.ini` | `GameUserSettingsClassName=/Script/PlagueTaleGO.BoardGameUserSettings` (sauvegarde des volumes) |
| Project Settings > Engine > Audio | `Default Sound Class` = `SC_SFX` |
| Project Settings > Packaging | `Additional Asset Directories to Cook` += `/Game/Audio`, `/Game/Data/Audio` (§ 9) |
| `DA_AudioLibrary` | `Default Attenuation` = `ATT_Default` |
| `PlagueTaleGO.Build.cs` | module `DeveloperSettings` (privé) |

`Content/Data/Audio/` : `DA_AudioLibrary`. `Content/Audio/` : `Classes/` (`SC_`), `Settings/` (`ATT_`, `SCon_`). Sons (`SW_` Sound Wave, `MSS_`
MetaSound Source) : `Content/Assets/Audio/` (`SFX/`, `Music/`…), cuits via les références de `DA_AudioLibrary`. Pas de Sound Cue.

## 8. Journal des décisions

| Date | Décision | Raison |
|---|---|---|
| 23/11/2026 | Pas de portage de l'AudioManager Godot : couche fine au-dessus du moteur | Concurrency, variation, bus et recyclage sont natifs dans UE (assets) |
| 23/11/2026 | Clés = Gameplay Tags natifs `Audio.*` (pas d'enum) | Hiérarchie, liste déroulante filtrée, même convention que `Board.Node.*` |
| 23/11/2026 | Une bibliothèque unique (`DA_AudioLibrary`), choisie dans les Project Settings (`UDeveloperSettings`) | Un seul endroit pour tous les sons, modifiable sans code |
| 23/11/2026 | Sons variables selon le contenu via `UBoardDefinition::SoundOverrides` | Suit « le visuel d'une case = son type » ; code mort accepté si inutilisé |
| 23/11/2026 | Sound Classes dès le départ | Seul réglage audio prévu pour le futur menu de volume ; coûteux à ajouter après coup |
| 23/11/2026 | `UWorldSubsystem` : pas de persistance entre niveaux | Choix de l'équipe : niveaux indépendants, pas de musique continue |
| 23/11/2026 | Pas de Sound Cue (MetaSounds si besoin) | `SC_` réservé aux Sound Classes ; MetaSounds remplacent les Cues dans UE5 |
| 23/11/2026 | Registre ici ; guide tout public = document partagé | Choix de l'équipe : tout le monde doit pouvoir intégrer un son |
| 24/11/2026 | Commentaires, logs et aide console en français | Norme du projet (`/Source/PlagueTaleGO/CLAUDE.md`) |
| 24/11/2026 | Son de déplacement générique : `ABoardPawn::MoveSoundEvent` réglé dans le BP | Le plus évolutif : un nouveau pion a son son sans code |
| 24/11/2026 | Ambiance de niveau = acteur Ambient Sound posé dans le niveau | Contrôlée directement par LD / GA ; ne s'arrête pas en fin de partie (à revoir si les GD le demandent) |
| 25/11/2026 | Son de déplacement joué au **début** du déplacement, contexte = case de destination | Demande de l'équipe (`ArrivalSoundEvent` renommé `MoveSoundEvent`) |
| 25/11/2026 | Survol : son seulement sur une case cliquable, 2D ; case avec objet = événement à part (`HoverItem`, contexte = type d'objet) ; joué dans `UGameFlowSubsystem::SubmitHover` (commun à tous les états) | Choix de l'équipe : le son dit « tu peux aller ici » ; le controller reste sans logique de tour |
| 25/11/2026 | Utilisation d'un objet : un seul événement `Item.Use` sur la case du joueur, selon le type d'objet. Le son de case superposé (`Item.UseOnNode`), ajouté le même jour, a été retiré | Choix de l'équipe : aucune situation où le son de case serait utile |
| 30/11/2026 | Sons du menu : un tag par moment (`Audio.Menu.*`) ; sons des boutons réglables par instance de `WBP_MenuButton` | Beaucoup de sons prévus dans le menu, intégrables sans code ; un même bouton générique pour tous les menus |
| 30/11/2026 | Musique du menu = Ambient Sound dans `L_MainMenu` ; fondu audio natif (`bShouldFadeAudio`) à chaque changement de niveau | Convention « décor sonore = acteur posé » ; aucun Sound Mix à maintenir |
| 06/12/2026 | Volumes du joueur : Sound Mix créé par niveau (pas d'asset), canaux dans les Project Settings, valeurs dans `UBoardGameUserSettings` | Ajouter un canal sans code ; push / pop symétriques, rien ne s'empile entre deux maps |
| 13/12/2026 | Détection : `Inhale` toujours, `DustInhaled` en plus si poussière, `Detected` (2D) au début de la chasse, joueur **ou** trace | Choix de l'équipe : trois moments distincts |
| 13/12/2026 | Ambiance de chasse = boucle 2D **partagée** (`AcquireSharedLoop2D` / `ReleaseSharedLoop`), coupée en fin de partie (`StopAllLoops` dans Victory / Defeat) | Plusieurs Créatures possibles : un seul battement de cœur, qui ne s'arrête qu'avec la dernière chasse |
| 13/12/2026 | Clic refusé : seulement une case, seulement si le joueur peut agir, seulement sans glisser (seuil en pixels) | Un clic sur une case non jouable lance aussi le glisser de la caméra |
| 15/12/2026 | `DustInhaled` retiré ; `Preparing` (boucle 3D) pendant le tour d'alerte, accrochée au visuel existant (`Show/HideUpcomingDetectionZone`), puis `Inhale` | `DustInhaled` se superposait à `Detected` ; un seul point d'entrée / sortie pour le visuel et le son du tour d'alerte |

## 9. Pièges UE rencontrés

- **Live Coding et nouvelles `UPROPERTY` / classes** : fermer l'éditeur, compiler, rouvrir.
- **Renommer une `UPROPERTY` réglée dans un BP perd sa valeur** (ex. `ArrivalSoundEvent` → `MoveSoundEvent`) :
  la ressaisir, ou ajouter un `PropertyRedirect` dans `DefaultEngine.ini` (`[CoreRedirects]`).
- **`VisibleInstanceOnly` n'apparaît pas dans les Class Defaults d'un BP** : en PIE, Shift+F1, puis sélectionner
  l'instance dans l'Outliner (équivalent de l'arbre « Remote » de Godot).
- **Référence soft dans un `.ini`** : rien ne garantit que le packaging suive le chemin de la bibliothèque →
  son dossier dans *Additional Asset Directories to Cook*, sinon le jeu packagé peut être muet.
- **Déplacer `DA_AudioLibrary`** : le `.ini` garde l'ancien chemin, qui ne marche que grâce au redirecteur laissé par l'éditeur.
  Après un *Fix Up Redirectors*, plus aucun son ne joue (« Aucun son pour … »). Remettre `Library` dans Project Settings > Board Audio
  après chaque déplacement (incident du 15/12/2026).
- **Son 3D sans atténuation = entendu partout comme un son 2D** → `DefaultAttenuation` de la bibliothèque.
- **Le listener est la caméra**, loin du plateau : une atténuation trop courte rend les sons 3D presque inaudibles
  (point de départ : Inner Radius 3000, Falloff 3000).
- **`Play*` vs `Spawn*`** (`UGameplayStatics`) : seul `Spawn*` renvoie le composant audio, nécessaire pour arrêter une boucle.
- **Supprimer un tag natif encore utilisé dans un asset** (ex. `Audio.Item.UseOnNode` dans `DA_AudioLibrary`) : la clé devient
  invalide (« None ») et le log signale un tag inconnu. Retirer d'abord l'entrée de l'asset, ou la nettoyer après compilation.
- **Sound Mix et hiérarchie des Sound Classes** : la hiérarchie est calculée avant le mix → `bApplyToChildren = true` pour
  que `SC_Master` agisse sur ses enfants ; les réglages se multiplient. Un mix poussé doit être retiré (`Pop`) : sinon un mix
  par map s'empilerait.
- **Boucles 2D et pause** : `SpawnSound2D` (donc `StartLoop2D`, ambiance de chasse comprise) marque le son `bIsUISound` : il continue
  pendant le menu pause.
- **Sons en pause** : seuls les sons `bIsUISound` jouent (vrai par défaut pour `PlaySound2D`, donc pour `UBoardAudioSubsystem::PlaySound2D`) ;
  les sons 3D et les Ambient Sounds du niveau sont suspendus pendant le menu pause.
- **Conversion vers `UBoardDefinition*`** (contexte) : un type seulement déclaré (`class UBoardNodeType;`) ne se convertit
  pas implicitement vers sa classe de base → inclure son header dans le `.cpp`.
