# Source/PlagueTaleGO/UI (+ Settings/) — Widgets génériques, interface en jeu, pause, paramètres

> Lire d'abord `/CLAUDE.md` (racine) puis `/Source/PlagueTaleGO/CLAUDE.md` (normes C++).
> Ce fichier couvre les widgets partagés par tous les menus (bouton, option, slider, selectbox, écran navigable), l'interface en jeu
> (boutons Pause / Relancer), le menu pause et le panneau des paramètres (`Settings/`).
> L'écran de fin de niveau (`BoardLevelEndWidget`) est documenté dans `Progression/CLAUDE.md`, les écrans du menu principal
> dans `MainMenu/CLAUDE.md`, le thème (tokens, styles, Board Text / Board Panel, animations) dans `UI/Theme/CLAUDE.md`.
> Branche de développement : `feature/submenus-interfaces`.

## 1. Fonctionnement (inspiré de Hitman GO)

- **En jeu** : deux boutons icônes discrets, **Pause** et **Relancer** (relance directe, sans confirmation). Cachés pendant la
  pause, à la victoire et quand on quitte le niveau. À la défaite, seul **Pause** est caché : Relancer permet de passer le délai
  de la relance automatique (`Progression/CLAUDE.md`).
- **Pause** : le jeu est mis en pause (`SetPause`), fond flouté (Background Blur), numéro et nom du niveau. Boutons :
  **Fermer**, **Relancer**, **Menu** (sélection des niveaux, caméra sur le niveau quitté, comme l'écran de fin),
  **Précédent / Suivant**, grisés avec un son de refus si la progression ne le permet pas (suivant non débloqué, niveau 1,
  map hors séquence). Refusée après la victoire ou la défaite et pendant un changement de niveau.
- **Paramètres** (écran titre uniquement) : mode d'affichage (◀ ▶ : plein écran, plein écran sans bordure, fenêtré),
  résolution (selectbox, grisée en sans bordure), un slider de volume par canal (Général, Musique, Effets par défaut,
  par pas de 10 %), Retour.
  **Tout s'applique et se sauvegarde dès qu'une valeur change** (`Saved/Config/<Plateforme>/GameUserSettings.ini`).

### Entrées

| Action | Souris | Clavier |
|---|---|---|
| Ouvrir la pause | bouton Pause | Échap, P |
| Fermer la pause | bouton Fermer | Échap, Retour arrière, P |
| Parcourir les boutons / options | survol | flèches, ZQSD / WASD (axe de l'écran) |
| Changer une option | flèches ◀ ▶, glisser le slider, liste de la selectbox | ← → sur la ligne surlignée (la selectbox change sans s'ouvrir) |
| Valider | clic | Entrée, Espace |

## 2. Fichiers

```
UI/
  MenuNavigableWidget.h/.cpp   UMenuNavigableWidget : base de tout élément parcouru au clavier (surlignage, disponibilité,
                               sons de survol / refus, Press, Adjust)
  MenuButtonWidget.h/.cpp      UMenuButtonWidget : bouton générique, texte et / ou icône (WBP_MenuButton, WBP_MenuIconButton)
  Theme/                       Thème : tokens (Project Settings > Board UI Theme), styles (UMenuWidgetStyle, UMenuButtonStyle,
                               UMenuSliderStyle, UMenuComboBoxStyle, UMenuPanelStyle), Board Text, Board Panel (Theme/CLAUDE.md)
  MenuOptionWidget.h/.cpp      UMenuOptionWidget : ligne « Libellé ◀ Valeur ▶ », courte liste de valeurs (WBP_MenuOption)
  MenuSliderWidget.h/.cpp      UMenuSliderWidget : ligne « Libellé [slider] 70 % », valeur 0..1 par pas (WBP_MenuSlider)
  MenuComboBoxWidget.h/.cpp    UMenuComboBoxWidget : ligne « Libellé [selectbox] », liste déroulante (WBP_MenuComboBox)
  MenuScreenWidget.h/.cpp      UMenuScreenWidget : base d'un écran de menu (navigation clavier, OnBackRequested)
  BoardHUD.h/.cpp              ABoardHUD : interface en jeu, pause, écran de fin, fondu d'entrée
  BoardGameHUDWidget.h/.cpp    UBoardGameHUDWidget : boutons Pause / Relancer (WBP_GameHUD)
  BoardPauseMenuWidget.h/.cpp  UBoardPauseMenuWidget : menu pause (WBP_PauseMenu)
  BoardLevelEndWidget.h/.cpp   Écran de fin (Progression/CLAUDE.md)
Settings/
  BoardGameUserSettings.h/.cpp UBoardGameUserSettings : sous-classe de UGameUserSettings, volumes par canal sauvegardés
  UI/BoardSettingsWidget.h/.cpp UBoardSettingsWidget : panneau des paramètres (WBP_Settings)
Hors des dossiers : FBoardVolumeChannel + UBoardAudioSettings::VolumeChannels, UBoardAudioSubsystem (Get/SetChannelVolume,
  Sound Mix), ABoardPlayerController (PauseAction, IMC_Menu en pause), UBoardLevelFlowSubsystem::TransitionTo (sort de la
  pause), EMainMenuScreen::Settings, DefaultEngine.ini (GameUserSettingsClassName), DefaultGame.ini (VolumeChannels)
```

## 3. Architecture

```
Écran (UMenuScreenWidget) ── liste ordonnée de UMenuNavigableWidget ── bouton / option / slider / selectbox
   ▲ Navigate / Confirm / Back                    │ OnBackRequested (bouton Retour / Fermer)
Controller (Enhanced Input) ──► HUD::écran actif   ▼
                                                HUD qui l'affiche : AMainMenuHUD → UMainMenuSubsystem::RequestBack
                                                                    ABoardHUD    → ClosePauseMenu

Pause : IA_Pause / bouton ─► ABoardHUD::OpenPauseMenu ─► SetPause(true) + ABoardPlayerController::SetMenuInputEnabled (IMC_Menu)
        Relancer / Menu / Précédent / Suivant ─► ABoardHUD::Request* ─► LevelFlow
        tout changement de niveau ─► UBoardLevelFlowSubsystem::OnTransitionStarted ─► ABoardHUD::PrepareLevelExit (pause fermée, UI cachée)
Volumes : UBoardSettingsWidget ─► UBoardAudioSubsystem::SetChannelVolume ─► UBoardGameUserSettings (sauvegarde) + Sound Mix
Affichage : UBoardSettingsWidget ─► UGameUserSettings (SetFullscreenMode, SetScreenResolution, ApplySettings)
```

- **Un écran ne sait pas qui l'affiche** : il diffuse `OnBackRequested`, le HUD décide (retour au titre, fermeture de la
  pause). Le même widget de paramètres pourrait s'afficher en pause sans changement (§ 6).
  Équivalent Godot : un signal `back_requested` émis par la scène du panneau, connecté par son parent.
- **Navigation clavier sans focus Slate** (comme le menu principal, pas de CommonUI) : l'axe de l'écran change d'élément,
  l'axe perpendiculaire appelle `Adjust` sur l'élément surligné (← → : option suivante, un pas de slider, entrée suivante
  de la selectbox). Le survol souris est géré une fois pour tous dans `UMenuNavigableWidget` (`NativeOnMouseEnter`).
- **Apparition / fermeture d'un écran** : le HUD appelle `ShowScreen` / `HideScreen` (`UMenuScreenWidget`). Animation optionnelle
  du WBP nommée `ShowAnim` : en avant à l'ouverture, à l'envers à la fermeture, l'écran n'est caché qu'à la fin (délégué natif
  `OnAnimationFinishedPlaying`). Pendant la fermeture : plus de clics, plus de clavier ; rouvrir repart en avant. La pause
  reprend le jeu dès le début de l'animation ; quitter le niveau cache le menu sans animation (`HideScreen(true)`).
  Équivalent Godot : `anim.play_backwards()` puis `await anim.animation_finished` avant `hide()`.
- **Pause = `APlayerController::SetPause`** : le monde ne tick plus, les timers s'arrêtent, les actions Enhanced Input sans
  *Trigger when Paused* ne se déclenchent plus (le plateau ne reçoit aucun clic). L'UI, les sons 2D d'interface
  (`PlaySound2D`, `bIsUISound = true` par défaut) et le `PlayerTick` du controller continuent.
  Équivalent Godot : `get_tree().paused = true` + `process_mode = ALWAYS` sur le menu.
- **Réglages du joueur = `UGameUserSettings`** (moteur) : résolution et mode d'affichage déjà gérés et sauvegardés ;
  `UBoardGameUserSettings` y ajoute les volumes. Équivalent Godot : un `ConfigFile` dans `user://` + `DisplayServer`.
- **Volumes = Sound Mix** : `UBoardAudioSubsystem` crée un Sound Mix à chaque niveau, y règle le volume de chaque Sound
  Class de canal (`SetSoundMixClassOverride`, enfants compris), le pousse au début du niveau et le retire à la fin.
  Équivalent Godot : `AudioServer.set_bus_volume_db` par bus.

## 4. Invariants (ne pas casser)

1. **`ABoardHUD` est le seul à mettre le jeu en pause et à l'en sortir** (`OpenPauseMenu` / `ClosePauseMenu` /
   `PrepareLevelExit`). Widgets et controller lui envoient des demandes.
2. **Quitter un niveau depuis l'interface passe par `ABoardHUD::Request*`**, puis `UBoardLevelFlowSubsystem`. Quelle que soit
   l'origine du changement, la pause est fermée et l'interface en jeu cachée par `ABoardHUD`, abonné à `OnTransitionStarted`
   (plus d'entrée pendant le fondu). Visuellement, le fondu recouvre déjà toute l'interface (`Progression/CLAUDE.md` § 3).
3. **`UBoardLevelFlowSubsystem::TransitionTo` sort de la pause** : un monde en pause ne fait plus avancer le timer du
   changement de niveau.
4. **Un écran de menu hérite de `UMenuScreenWidget`** et ses éléments de `UMenuNavigableWidget` ; ils ne sont jamais
   focusables (Is Focusable décoché sur chaque Button, warning `[UI]` sinon).
5. **Les widgets ne connaissent aucun réglage** : option, slider et selectbox affichent une valeur, leur propriétaire
   l'interprète (`OptionId` pour reconnaître une ligne générée).
6. **Un volume se lit et se règle uniquement par `UBoardAudioSubsystem::Get/SetChannelVolume`** ; les canaux n'existent que
   dans Project Settings > Board Audio > Volume Channels. Ne jamais modifier `USoundClass::Properties` à l'exécution.
7. **Le `Id` d'un canal est sa clé de sauvegarde** : le renommer remet le volume du joueur à `DefaultVolume`.

## 5. Configuration (dans l'éditeur)

| Où | Réglage |
|---|---|
| `DefaultEngine.ini` | `[/Script/Engine.Engine] GameUserSettingsClassName=/Script/PlagueTaleGO.BoardGameUserSettings` (fait) |
| Project Settings > Game > Board Audio > `Volume Channels` | `Id`, `Display Name`, `Sound Class`, `Default Volume` (Master / Music / Effects pré-remplis dans `DefaultGame.ini`) |
| `UI/Widgets/WBP_MenuIconButton` (parent `MenuButtonWidget`) | Size Box `SizeBox` > Button `Button` (**Is Focusable décoché**) > Image `Icon`. L'icône se choisit par instance (`Icon Brush`), la teinte et la taille viennent du style (`Icon`) |
| `UI/Widgets/WBP_MenuOption` (parent `MenuOptionWidget`) | Border `Background` (**Visible**) > Horizontal Box : TextBlock `Label`, `PreviousButton` (WBP_MenuIconButton), TextBlock `Value`, `NextButton` (WBP_MenuIconButton). Sur les 2 flèches : `Icon Brush` et `Style` ; leurs sons sont coupés par le code (la ligne joue les siens) |
| `UI/Widgets/WBP_MenuSlider` (parent `MenuSliderWidget`) | Border `Background` (**Visible**) > Horizontal Box : TextBlock `Label`, Slider `Slider` (**Is Focusable décoché** ; *Mouse Uses Step* optionnel, la valeur est arrondie au pas par le C++), TextBlock `Value` (%) |
| `UI/Widgets/WBP_MenuComboBox` (parent `MenuComboBoxWidget`) | Border `Background` (**Visible**) > Horizontal Box : TextBlock `Label`, ComboBox (String) `ComboBox` (**Is Focusable décoché**, aucune option par défaut : remplie par le code). Style de la selectbox et de la liste : `Menu Combo Box Style` (`UI/Theme/CLAUDE.md`), sinon celui du WBP |
| `UI/HUD/MainMenu/WBP_Settings` (parent `BoardSettingsWidget`) | `WindowModeOption` (WBP_MenuOption), `ResolutionComboBox` (WBP_MenuComboBox), Vertical Box `VolumeList` (vide, rempli au lancement), `BackButton` (WBP_MenuButton) ; Class Defaults : `Volume Slider Class` = `WBP_MenuSlider`, `Volume Steps`, `Resolution Presets` (1920x1080, 2560x1440 ; vide = toutes les résolutions de l'écran). Racine **Not Hit-Testable** |
| `UI/HUD/Level/WBP_GameHUD` (parent `BoardGameHUDWidget`) | `PauseButton`, `RestartButton` (WBP_MenuIconButton), racine **Not Hit-Testable** |
| `UI/HUD/Level/WBP_PauseMenu` (parent `BoardPauseMenuWidget`) | Background Blur plein écran ; `ResumeButton`, `RestartButton`, `MenuButton`, `PreviousLevelButton`, `NextLevelButton` (WBP_MenuIconButton) ; optionnels `LevelNumberText`, `LevelNameText`. Navigation horizontale par défaut (`Navigation Axis`). Animation optionnelle `ShowAnim` (ouverture ; jouée à l'envers à la fermeture) |
| `Blueprints/UI/BP_BoardHUD` | `Game HUD Widget Class` = `WBP_GameHUD`, `Pause Menu Widget Class` = `WBP_PauseMenu` |
| `Blueprints/BP_BoardPlayerController` | `Pause Action` = `IA_Pause`, `Menu Mapping Context` = `IMC_Menu`, `Menu Navigate / Confirm / Back Action` = `IA_MenuNavigate / Confirm / Back` |
| `Input/Board/IA_Pause` (Digital, trigger Pressed) | Dans `IMC_Board` : Échap et P. **Trigger when Paused coché** (P ferme aussi la pause) |
| `Input/MainMenu/IA_MenuNavigate`, `IA_MenuConfirm`, `IA_MenuBack` | **Trigger when Paused coché** (sinon le clavier ne fait rien dans la pause ; sans effet sur le menu principal) |
| `Blueprints/MainMenu/BP_MainMenuHUD` | `Screen Widget Classes` : `Settings` → `WBP_Settings` |
| `WBP_GameHUD` / `WBP_PauseMenu` | `PauseButton` et `ResumeButton` : vider `Click Sound` (le HUD joue `Audio.Menu.PauseOpen` / `PauseClose`) |
| `Assets/Textures/Icons/` | Textures des icônes (`T_Icon_ArrowLeft`, `T_Icon_Restart`…), *Texture Group* = UI, *Compression* = UserInterface2D |

## 6. Recettes

**Ajouter un canal de volume** (aucun code) : créer la Sound Class (`SC_`, enfant de `SC_Master`), l'assigner aux sons
concernés, puis Project Settings > Board Audio > `Volume Channels` > + (`Id` unique et définitif). Le slider apparaît seul.

**Changer les résolutions proposées** (aucun code) : `WBP_Settings` > Class Defaults > `Resolution Presets`. Vide = toutes les
résolutions de l'écran (`GetSupportedFullscreenResolutions`). La résolution actuelle est toujours ajoutée à la liste.

**Ajouter une option aux paramètres** (ex. VSync, qualité graphique)
1. Choisir le type de ligne : peu de valeurs → `UMenuOptionWidget` (◀ ▶), une valeur continue → `UMenuSliderWidget`,
   une longue liste → `UMenuComboBoxWidget`.
2. `UBoardSettingsWidget` : un `UPROPERTY(meta = (BindWidget))` de ce type, ses valeurs dans `Refresh*` (`SetValues` /
   `SetValue` / `SetOptions`), son délégué → appliquer via `UGameUserSettings` (`SetVSyncEnabled`,
   `SetOverallScalabilityLevel`…) puis `ApplySettings(false)`. Une valeur propre au jeu : un `UPROPERTY(Config)` dans
   `UBoardGameUserSettings`.
3. L'ajouter à `SetNavigableButtons` (ordre = ordre clavier). 4. Dans `WBP_Settings`, le WBP de ligne avec le même nom.

**Ajouter un bouton à la pause** : un `WBP_MenuIconButton` dans `WBP_PauseMenu`, le membre `BindWidget`, son `OnClicked`
→ une demande à `ABoardHUD`, et l'ajouter à `SetNavigableButtons`.

**Paramètres aussi dans la pause** (non demandé pour l'instant) : `ABoardHUD` affiche `WBP_Settings` à la place du menu
pause (même schéma : `OnBackRequested` → retour au menu pause) et `GetActiveMenuScreen` renvoie l'écran du dessus.
Les Ambient Sounds du niveau sont suspendus en pause : le réglage de la musique ne s'entendra que sur les sons d'interface.

**Nouvel écran de menu** : sous-classe de `UMenuScreenWidget` (menu principal : `UMainMenuScreenWidget`, recette dans
`MainMenu/CLAUDE.md`).

**Icône sur un bouton** : `WBP_MenuIconButton`, `Icon Brush` sur l'instance ; style à icône : `Icon` > couleurs, `Icon Size`.

## 7. Journal des décisions

| Date | Décision | Raison |
|---|---|---|
| 06/12/2026 | Navigation extraite dans `UMenuScreenWidget` / `UMenuNavigableWidget` (dossier `UI/`) | Réutilisée par le menu principal, les paramètres et la pause ; principe des « activatable widgets » de CommonUI, sans CommonUI |
| 06/12/2026 | Bouton icône = même classe `UMenuButtonWidget` (Image `Icon` optionnelle), autre WBP | Un seul bouton générique, styles partagés |
| 06/12/2026 | Paramètres accessibles depuis le titre uniquement ; widget indépendant du menu | Choix de l'équipe ; réutilisable en pause plus tard |
| 06/12/2026 | Réglages : mode d'affichage, résolution, volumes Général / Musique / Effets ; tout en direct | Choix de l'équipe |
| 06/12/2026 | Sauvegarde = sous-classe de `UGameUserSettings` | Pratique standard UE (résolution et mode déjà gérés) |
| 06/12/2026 | Volumes = Sound Mix créé par niveau dans `UBoardAudioSubsystem`, canaux déclarés dans les Project Settings | Aucun asset à maintenir ; ajouter un canal sans code |
| 06/12/2026 | Pause = `SetPause` ; pilotée par `ABoardHUD` ; `TransitionTo` sort de la pause | Bloque le plateau sans code dans les états ; timers sinon figés |
| 06/12/2026 | Menu de la pause → sélection des niveaux (comme l'écran de fin) | Choix de l'équipe |
| 06/12/2026 | Relancer en jeu sans confirmation ; Précédent / Suivant grisés + son de refus | Choix de l'équipe |
| 06/12/2026 | Paramètres : volume = slider (pas conservé), mode d'affichage = ◀ ▶, résolution = selectbox | Retour de l'équipe après test (lignes trop génériques) |
| 06/12/2026 | Résolutions = liste fixe `Resolution Presets` (1920x1080, 2560x1440), vide = détection auto, filtrée à la taille de l'écran | Choix de l'équipe |
| 06/12/2026 | Selectbox au clavier : ← → changent la valeur sans ouvrir la liste | La liste déroulante passe par le focus Slate, que les menus n'utilisent pas |
| 08/12/2026 | Apparence des widgets de menu = thème (`UI/Theme/`) : un style par type de widget, animations `HighlightAnim` / `PressAnim`, `Design Preview State` | Intégration de la DA par toute l'équipe (`UI/Theme/CLAUDE.md` § 7) |
| 09/12/2026 | Ouverture / fermeture des écrans animées par `ShowAnim` (une animation, jouée à l'envers à la fermeture) ; la pause reprend le jeu dès le début de la fermeture | Choix de l'équipe ; même règle de nommage que `HighlightAnim` / `PressAnim`, aucun nœud dans le graph |
| 11/12/2026 | Flèches ◀ ▶ des lignes d'option = `UMenuButtonWidget` (WBP_MenuIconButton) ; sons des flèches coupés (`ClearSounds`) | Flèches dans le thème (style, survol, animations) ; pas de double son avec ceux de la ligne |
| 11/12/2026 | Écran de fin = `UMenuScreenWidget` (affiché par `ShowScreen`, `ShowAnim` comme les menus) | Même animation d'apparition que les autres écrans |

## 8. Pièges UE rencontrés

- **Pause et timers** : `SetPause(true)` fige `FTimerManager` → un changement de niveau lancé en pause ne partait jamais
  (corrigé dans `TransitionTo`). Tout nouveau timer déclenché depuis la pause a le même problème.
- **Actions Enhanced Input en pause** : ignorées sauf *Trigger when Paused* coché sur l'Input Action.
- **`PlayerTick` tourne en pause** (le controller tick même en pause) : garde-fou `IsPaused()` dans `ABoardPlayerController`.
- **UMG au-dessus du fondu** : `StartCameraFade` est dessiné sous les widgets → image de fondu Slate au-dessus de tout le
  viewport, qui recopie le fondu de caméra (`UBoardLevelFlowSubsystem`). Plus besoin de cacher un widget avant un fondu.
- **Résolution / mode d'affichage sans effet en PIE** (la fenêtre est celle de l'éditeur) : tester en *Standalone Game*.
  `ConfirmVideoMode` avant `ApplySettings`, sinon le moteur peut revenir à l'ancien mode au lancement suivant.
- **Sound Mix et classes enfants** : la hiérarchie des Sound Classes est calculée avant le mix → `bApplyToChildren = true`
  pour que `SC_Master` agisse sur ses enfants ; les volumes se multiplient (Général 50 % × Musique 50 % = 25 %).
- **Survol d'une ligne** : `NativeOnMouseEnter` ne se déclenche que si un enfant est *Visible* (Border `Background`).
- **Slider ou ComboBox focusable** : après un clic, il garde le focus Slate et capte ← → / Entrée avant Enhanced Input
  (le slider bougerait au lieu de la ligne surlignée) → *Is Focusable* décoché dans les WBP.
- **Pas d'un slider à la souris** : `USlider` envoie une valeur continue pendant le glisser ; `UMenuSliderWidget` l'arrondit au pas.
- **ComboBox et `ESelectInfo::Direct`** : `SetSelectedIndex` déclenche aussi `OnSelectionChanged` (type `Direct`) ; seuls les
  autres types (clic dans la liste) viennent du joueur. Ne pas vider la liste pendant ce délégué (`SetOptions` ne la
  reconstruit que si elle change).
- **Cacher un widget à la fin d'une animation** : l'événement BP *On Animation Finished* peut être surchargé dans un WBP sans
  appeler Parent → `UMenuScreenWidget` écoute le délégué natif `OnAnimationFinishedPlaying`, que le graph ne peut pas couper.
- **Déplacer une `UPROPERTY` vers une classe parente** (ex. `HoverSound` de `UMenuButtonWidget` vers `UMenuNavigableWidget`)
  garde les valeurs des BP (même nom). La renommer, non (`[CoreRedirects]`).

## 9. Questions ouvertes

- Icônes définitives des boutons (GA).
- Paramètres dans la pause, VSync, qualité graphique, langue : non demandés (recettes § 6).
- Réinitialiser les paramètres (bouton « Défauts ») : non demandé (`UGameUserSettings::SetToDefaults` + rafraîchir).
