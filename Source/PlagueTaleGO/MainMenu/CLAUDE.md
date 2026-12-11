# Source/PlagueTaleGO/MainMenu — Menu principal et sélection des niveaux

> Lire d'abord `/CLAUDE.md` (racine) puis `/Source/PlagueTaleGO/CLAUDE.md` (normes C++).
> Ce fichier couvre la map du menu (`L_MainMenu`) : écran titre, paramètres, sélection des niveaux sur un rail,
> rapprochement sur une zone, lancement d'un niveau.
> Widgets génériques (bouton, option, slider, selectbox, écran navigable) et panneau des paramètres : `UI/CLAUDE.md`.
> Le passage d'un niveau à l'autre (fondu, sauvegarde, séquence) est dans `Progression/CLAUDE.md`.
> Branche de développement : `feature/MainMenu`.

## 1. Fonctionnement (inspiré de Hitman GO)

- **Une seule map, une scène 3D** : les « écrans » sont des **points de vue de caméra** (view targets) avec un widget
  par-dessus. Le fond est le décor, posé librement par les GA / LD.
- Enchaînement :
  ```
  Settings ◄──Paramètres── Title ──Jouer (fondu au noir)──► LevelSelect ──clic zone / Entrée──► LevelFocus ──Commencer──► Launching ──► niveau
     └──Retour / Échap──────► ▲                                 │   ▲                                │
                              └──Retour / Échap (fondu)─────────┘   └────────Quitter / Échap─────────┘
  Écran de fin d'un niveau > Menu ──► L_MainMenu directement sur LevelSelect, caméra sur le niveau quitté
  ```
- **Sélection** : les niveaux sont des zones posées le long d'un fil (une spline). La caméra glisse sur ce rail et
  s'**aimante** toujours sur un niveau. En venant du titre : premier niveau débloqué non terminé.
- **Déblocage séquentiel** (règle de `UBoardLevelFlowSubsystem::IsLevelUnlocked`) : le niveau N est jouable si N-1 est
  terminé. Un niveau verrouillé reste visible et sélectionnable sur le rail, mais son rapprochement est refusé (son de refus).
- **Rapprochement** : blend de caméra vers la caméra de la zone (`FocusCamera`), panneau d'infos (numéro, nom, état)
  avec Commencer / Quitter.
- **Lancement** : l'interface disparaît, fondu au noir image + son (`UBoardLevelFlowSubsystem::OpenLevel`).
- **Paramètres** : panneau par-dessus la caméra du titre (`UBoardSettingsWidget`, contenu dans `UI/CLAUDE.md`).

### Entrées

| Action | Souris | Clavier |
|---|---|---|
| Choisir un bouton | survol | ↑ ↓ (titre, paramètres), ← → (panneau d'infos), ZQSD / WASD aussi |
| Changer une option (paramètres) | flèches ◀ ▶, slider, selectbox | ← → |
| Valider | clic | Entrée, Espace |
| Retour | bouton Retour / Quitter | Échap, Retour arrière |
| Niveau suivant / précédent | molette (1 cran = 1 niveau), flèches à l'écran | ↑ ↓ |
| Parcourir librement le rail | clic gauche maintenu + glisser (aimantation au relâchement) | — |
| Se rapprocher d'un niveau | clic sur sa zone | Entrée (niveau sélectionné) |

## 2. Fichiers

```
MainMenu/
  MainMenuTypes.h                 EMainMenuScreen (dont Settings), EMenuLevelState, FMainMenuTimings (durées réglées dans BP_MainMenuGameMode)
  MainMenuGameMode.h/.cpp         AMainMenuGameMode : pas de pion ; trouve la caméra du titre (tag) et le rail, appelle StartMenu
  MainMenuSubsystem.h/.cpp        UMainMenuSubsystem (World) : écran courant, caméra active, zones, sélection, demandes Request*
  MainMenuPlayerController.h/.cpp AMainMenuPlayerController : Enhanced Input → écran affiché ou subsystem ; clic / glisser ; survol
  MainMenuHUD.h/.cpp              AMainMenuHUD : un widget par écran (TMap), fondu d'entrée de la map, OnBackRequested → RequestBack
  MenuLevelRail.h/.cpp            AMenuLevelRail (placé) : spline + caméra qui glisse dessus, lissage, bornes, glisser
  MenuLevelNode.h/.cpp            AMenuLevelNode (placé, un par niveau) : map, ClickVolume, FocusCamera, visuels par Component Tags
  UI/MainMenuScreenWidget.h/.cpp  UMainMenuScreenWidget : base d'un écran du menu (GetMenu) ; navigation : UMenuScreenWidget (UI/)
  UI/MainMenuTitleWidget.h/.cpp   Écran titre : PlayButton, SettingsButton, QuitButton
  UI/MainMenuLevelSelectWidget    Sélection : NextLevelButton, PreviousLevelButton, BackButton?, LevelNameText?
  UI/MainMenuLevelInfoWidget      Panneau d'infos : StartButton, BackButton, LevelNumberText?, LevelNameText?, StatusText?
UI/ et Settings/ (documentés dans UI/CLAUDE.md)
  MenuScreenWidget, MenuNavigableWidget, MenuButtonWidget, MenuOptionWidget, MenuSliderWidget, MenuComboBoxWidget ;
  UI/Theme/ (styles, tokens, Board Text : UI/Theme/CLAUDE.md) ;
  Settings/UI/BoardSettingsWidget (écran Settings)
Hors des dossiers : UBoardLevelFlowSubsystem (OpenLevel, IsLevelUnlocked, ConsumeMenuReturn, fondu audio),
  UBoardLevelSequence::GetPackageName (sans préfixe PIE), AudioTags (Audio.Menu.*), UBoardSubsystem (pas d'erreur hors plateau)
```

`?` = `BindWidgetOptional` (le WBP compile sans ce widget).

## 3. Architecture

```
AMainMenuGameMode::StartPlay ──► UMainMenuSubsystem::StartMenu(caméra titre, rail, durées)
                                    │ GatherLevelNodes : zones → index dans DA_LevelSequence, état (LevelFlow), bornes du rail
                                    │ ConsumeMenuReturn ? → LevelSelect sur le niveau quitté : sinon → Title
                                    ▼
Entrées ─► AMainMenuPlayerController
            ├─ Navigate / Confirm / Back ─► écran affiché (AMainMenuHUD::GetActiveScreenWidget) ─► Request*
            │                                (sans écran ou non traité : Back ─► RequestBack)
            └─ molette, clic / glisser, survol des zones ─► UMainMenuSubsystem (monde 3D)
UMainMenuSubsystem ─► SetScreen (seul endroit) ─► OnScreenChanged ─► AMainMenuHUD (affiche le widget de l'écran)
                   ─► SetViewTarget / SetViewTargetWithBlend (seul à choisir la caméra) ─► AMenuLevelRail::MoveTo / DragBy
                   ─► UBoardLevelFlowSubsystem::OpenLevel (lancement) ; UBoardAudioSubsystem (Audio.Menu.*)
```

- **Même schéma que le plateau** : GameMode qui lance, subsystem chef d'orchestre, controller sans logique, HUD qui observe.
  Équivalent Godot : un autoload « MenuManager » + une scène 3D avec des `Camera3D` activées tour à tour.
- **Caméras = view targets** : la caméra du titre (CameraActor), celle du rail, celle de chaque zone. `SetViewTargetWithBlend`
  fait le rapprochement (ease in / out, natif) ; le fondu au noir titre ↔ sélection change de caméra dans le noir.
  Équivalent Godot : `Camera3D.make_current()` + un Tween, géré par le moteur. Tout se cadre dans le viewport (WYSIWYG).
- **Le rail ne décide rien** : le subsystem lui donne une distance (aimantation) ou un glissement ; il lisse et borne.
- **Clavier sans focus Slate** : boutons non focusables, toutes les touches passent par Enhanced Input. Chaque écran tient
  une liste ordonnée de boutons et un index surligné ; le survol souris déplace le surlignage. Pas de CommonUI (§ 9).
  Mécanisme commun à tous les menus : `UMenuScreenWidget` (`UI/CLAUDE.md`).
- **Bouton Retour d'un écran** : l'écran diffuse `OnBackRequested`, `AMainMenuHUD` le transmet à `RequestBack` (même effet
  qu'Échap). Un écran comme les paramètres ne dépend donc pas du menu.
- **Clic sur une zone** : seul son `ClickVolume` est testé (`UPrimitiveComponent::LineTraceComponent`), zone par zone :
  le décor ne bloque jamais le clic, aucun canal de collision à configurer.

## 4. Invariants (ne pas casser)

1. **`UMainMenuSubsystem` est le seul à changer d'écran (`SetScreen`) et de caméra.** Widgets et controller envoient des
   demandes (`Request*`) ; le subsystem les refuse si l'écran courant ou un fondu ne le permet pas.
2. **Le lancement d'un niveau passe par `UBoardLevelFlowSubsystem::OpenLevel`**, jamais par un `OpenLevel` direct.
   Aucun nom de map en dur : une zone référence sa map, son index vient de `DA_LevelSequence`.
3. **Comparer des maps uniquement avec `UBoardLevelSequence::GetPackageName`** (retire le préfixe PIE, § 10).
4. **Une zone ne contient aucune règle** : son état (verrouillé, débloqué, terminé) lui est donné par le subsystem, qui
   le lit dans `UBoardLevelFlowSubsystem`. La règle de déblocage n'existe que dans `IsLevelUnlocked`.
5. **Les boutons de menu ne sont jamais focusables** (« Is Focusable » décoché dans `WBP_MenuButton`) : le clavier passe
   par Enhanced Input. Un bouton focusable volerait les flèches et Entrée après un clic (warning `[UI]` au démarrage).
6. **Les widgets d'écran laissent passer les clics** : racine *Not Hit-Testable*, seuls les boutons sont *Visible*.
   Sinon les clics n'atteignent plus les zones 3D.
7. **Un son de menu passe par `UBoardAudioSubsystem`** avec un tag `Audio.Menu.*` (registre : `Audio/CLAUDE.md`).

## 5. Configuration (dans l'éditeur)

| Où | Réglage |
|---|---|
| Project Settings > Maps & Modes | `Game Default Map` / `Editor Startup Map` = `L_MainMenu` |
| Project Settings > Game > Board Levels | `Menu Level` = `L_MainMenu` (active le bouton Menu de l'écran de fin) |
| `Levels/MainMenu/L_MainMenu` | World Settings > GameMode Override = `BP_MainMenuGameMode` ; scène : § 6 |
| `Blueprints/MainMenu/BP_MainMenuGameMode` | Controller / HUD = les BP du menu, `Default Pawn Class` = None, `Title Camera Tag`, `Timings` (fondu titre, blend du rapprochement, fondu du lancement optionnel) |
| `Blueprints/MainMenu/BP_MainMenuPlayerController` | `IMC_Menu`, les 5 actions, `Drag Threshold` |
| `Blueprints/MainMenu/BP_MainMenuHUD` | `Screen Widget Classes` : Title → `WBP_MainMenuTitle`, Settings → `WBP_Settings`, LevelSelect → `WBP_LevelSelect`, LevelFocus → `WBP_LevelInfo` (Launching : aucun, l'interface disparaît) |
| `Blueprints/MainMenu/BP_MenuLevelRail` / `BP_MenuLevelNode` | Visuels et réglages par défaut (vitesse d'aimantation, sens du glisser…) |
| `Input/MainMenu/` | `IA_MenuNavigate` (Axis2D, Pressed), `IA_MenuConfirm` / `IA_MenuBack` (Pressed), `IA_MenuScroll` (Axis1D), `IA_MenuPointer` (bouton gauche) ; `IMC_Menu` : flèches / ZQSD / WASD avec *Swizzle YXZ* (+ *Negate*), Entrée, Espace, Échap, Retour arrière, molette, clic gauche |
| `UI/Widgets/WBP_MenuButton` | Size Box `SizeBox` (optionnel) > Button `Button` (**Is Focusable décoché**) > TextBlock `Label` (autres widgets génériques : `UI/CLAUDE.md` § 5) |
| `UI/Styles/` | Data Assets de style du thème (`Menu Button Style`, un par famille de boutons ; autres styles : `UI/Theme/CLAUDE.md`) |
| `UI/HUD/MainMenu/` | `WBP_MainMenuTitle`, `WBP_Settings` (`UI/CLAUDE.md` § 5), `WBP_LevelSelect`, `WBP_LevelInfo` (noms des widgets : § 2). Animation optionnelle `ShowAnim` par écran : apparition, puis disparition à l'envers au changement d'écran (`UI/CLAUDE.md` § 3) |

## 6. Construire la scène du menu (LD / GA, sans code)

1. **Titre** : un CameraActor qui cadre la scène statique, avec le tag `MenuTitleCamera` dans **Details > Actor > Tags**
   (le nom dans l'Outliner n'est pas un tag). « Auto Activate for Player » désactivé.
2. **Rail** : un seul `BP_MenuLevelRail`. Éditer sa spline pour qu'elle passe par les zones, **début de la spline = niveau 1**
   (bas de l'écran). Alt + glisser un point de spline pour en ajouter. Cadrer la `Camera` (enfant de `CameraMount`) dans
   le viewport du BP : c'est l'angle de la vue de dessus. `Preview Distance` déplace la caméra le long du rail dans l'éditeur.
3. **Zones** : un `BP_MenuLevelNode` par niveau de `DA_LevelSequence`, le long du rail. Sur chaque instance : `Level`,
   taille du `ClickVolume` (la zone cliquable), cadrage de la `FocusCamera` (laisser la place du panneau ; clic droit >
   *Pilot* pour cadrer depuis le viewport).
4. **Visuels selon l'état, sans script** : ajouter des composants enfants à la zone (mesh, texte…) avec un **Component Tag** :

   | Tag | Visible quand le niveau est… |
   |---|---|
   | `MenuLocked` / `MenuUnlocked` / `MenuCompleted` | verrouillé / débloqué non terminé / terminé |
   | `MenuSelected` | celui sur lequel la caméra est aimantée |
   | `MenuHovered` | sous la souris |

   Les tags se combinent (tous les critères doivent être remplis). Un composant sans tag est toujours visible.
   Les événements BP `On Level State Changed`, `On Selection Changed`, `On Hover Changed` restent disponibles pour des animations.
5. **Sons** : musique et ambiances = acteurs **Ambient Sound** posés dans la map (musique : Sound Class `SC_Music`, en boucle,
   sans atténuation). Une ambiance par zone avec atténuation : l'auditeur est la caméra, le fondu se fait en glissant sur le rail.

## 7. Recettes

**Ajouter un niveau au menu** : l'ajouter à `DA_LevelSequence` (`Progression/CLAUDE.md`), puis poser un `BP_MenuLevelNode`
dans `L_MainMenu` avec ce `Level`, sur le rail. Sans zone : log `[MainMenu] … sans zone dans le menu`, niveau non sélectionnable.

**Ajouter un écran** (ex. crédits)
1. Une valeur **à la fin** de `EMainMenuScreen` ; une sous-classe C++ de `UMainMenuScreenWidget` (boutons en `BindWidget`,
   `SetNavigableButtons` dans `NativeOnInitialized`, bouton Retour → `RequestBack()`) ; son WBP.
   Écran réutilisable hors du menu : hériter directement de `UMenuScreenWidget` (ex. `UBoardSettingsWidget`).
2. Les transitions dans `UMainMenuSubsystem` : une demande `Request*` qui vérifie l'écran courant puis `SetScreen`
   (ou `FadeToScreen` / `BlendToViewTarget` si la caméra change), et le retour dans `RequestBack`.
3. L'entrée dans `BP_MainMenuHUD` > `Screen Widget Classes`. Mettre à jour le schéma du § 1.

**Afficher une nouvelle info dans le panneau** (ex. objectifs) : la donnée vient d'un système de jeu (`UBoardLevelFlowSubsystem`,
sauvegarde…), exposée en `BlueprintPure`. Dans `UMainMenuLevelInfoWidget` : un `UPROPERTY(meta = (BindWidgetOptional))`
rempli dans `Refresh()` ; dans `WBP_LevelInfo`, le widget de même nom.

**Ajouter un bouton à un écran** : un `WBP_MenuButton` (ou `WBP_MenuIconButton`) dans le WBP, le membre `BindWidget` dans
la classe C++, son `OnClicked` → une demande au subsystem, et l'ajouter à `SetNavigableButtons` (ordre = ordre de
navigation clavier). Un bouton hors de cette liste se surligne seul au survol (ex. flèches du rail).

**Nouveau style de bouton** : `UI/Styles/` > clic droit > Miscellaneous > Data Asset > `Menu Button Style`, puis le choisir
dans `Style` des instances. Couleurs et police viennent du thème : `UI/Theme/CLAUDE.md` § 6. L'aperçu se met à jour seul.

**Ajouter un son de menu** : tag `Audio.Menu.*` (recette de `Audio/CLAUDE.md`), joué par `PlayMenuSound` dans le subsystem,
ou réglé sur un bouton (`Hover Sound`, `Click Sound`, `Denied Sound`). Vider le `Click Sound` d'un bouton dont l'action joue
déjà un son de transition (Jouer, flèches, Commencer, Quitter).

**Changer la règle de déblocage** : uniquement `UBoardLevelFlowSubsystem::IsLevelUnlocked`. Faire valider par les GD.

**Durée de fondu propre à une transition** : `OpenLevel(Index, FadeDurationOverride)` (≥ 0 : remplace `Fade Duration`).
Exemple : `Timings` > `Launch Fade Duration` (case Override) pour le bouton Commencer.

## 8. Commandes console (PIE, touche ² ; absentes du Shipping)

Celles de `Progression/CLAUDE.md` § 7, utiles ici : `LevelFlow.Menu` (rouvre le menu sur la sélection, relit l'état des
niveaux), `LevelFlow.SetCompleted N [0|1]`, `LevelFlow.ResetProgress`, `LevelFlow.Open N`, `LevelFlow.Dump`.
Le menu lit l'état des niveaux à son ouverture : après une commande de progression, `LevelFlow.Menu`.

## 9. Journal des décisions

| Date | Décision | Raison |
|---|---|---|
| 30/11/2026 | Menu = une map 3D, écrans = view targets + un widget par écran | Modèle Hitman GO ; cadrage WYSIWYG par les GA / LD |
| 30/11/2026 | `UMainMenuSubsystem` (World) chef d'orchestre, inerte hors de `AMainMenuGameMode` | Même schéma que le plateau (GameMode → subsystem ← controller) |
| 30/11/2026 | Rapprochement = `SetViewTargetWithBlend` vers une caméra par zone ; titre ↔ sélection = fondu au noir | Natif, aucun calcul de pose ; caméras placées à la main |
| 30/11/2026 | Rail = spline + caméra dédiée (pas `ABoardCameraRig`) | Le fil pourra se courber ; le rig du plateau a d'autres entrées (comportements de caméra) |
| 30/11/2026 | Pas de CommonUI : navigation clavier par index surligné, boutons non focusables, entrées par Enhanced Input | Menu de 4 écrans ; CommonUI (viewport client, data tables d'inputs) trop lourd pour l'équipe ; le focus Slate se perd au clic dans le monde |
| 30/11/2026 | Apparence des boutons = Data Asset `UMenuButtonStyle` choisi par instance ; texte et sons par instance | Retour de l'équipe (rien n'était réglable hors du WBP) ; principe des styles CommonUI |
| 30/11/2026 | Déblocage séquentiel ; niveau verrouillé visible, rapprochement refusé | Choix de l'équipe (modèle Hitman GO) |
| 30/11/2026 | Bouton Menu de l'écran de fin → sélection, caméra sur le niveau quitté | Choix de l'équipe (modèle Hitman GO) |
| 30/11/2026 | Échap sur la sélection → retour au titre en fondu | Choix de l'équipe |
| 30/11/2026 | Molette = 1 niveau par cran ; glisser = déplacement libre puis aimantation ; clic sur une zone = rapprochement direct | Valeurs par défaut proposées, validées en test |
| 30/11/2026 | Visuels des zones par Component Tags (`MenuLocked`…) | Aucun script BP pour les GA / LD |
| 30/11/2026 | Clic sur une zone = `LineTraceComponent` sur son `ClickVolume` | Le décor ne bloque jamais ; aucun canal de collision à créer |
| 30/11/2026 | Musique du menu = Ambient Sound posé dans la map | Convention audio du projet ; pas de musique par écran pour l'instant |
| 30/11/2026 | Fondu de lancement réglable séparément (`Launch Fade Duration`) | Demande de l'équipe |
| 30/11/2026 | Paramètres = bouton cliquable branché sur `RequestOpenSettings` (log + son de refus) | Point d'accroche de la feature suivante |
| 06/12/2026 | Écran `Settings` depuis le titre, même caméra, sans fondu ; widget indépendant du menu (`UI/CLAUDE.md`) | Choix de l'équipe (paramètres au titre uniquement) |
| 06/12/2026 | Navigation des écrans extraite dans `UMenuScreenWidget` ; bouton Retour = `OnBackRequested` relayé par le HUD | Partagée avec les paramètres et la pause |

## 10. Pièges UE rencontrés

- **Actor Tag ≠ nom dans l'Outliner** : la caméra du titre se trouve par Details > Actor > Tags. Sans tag : erreur
  `[MainMenu] Aucune caméra de titre`, le menu démarre sur le rail et ne peut plus revenir au titre.
- **Préfixe PIE dans les références de maps** : en PIE, une référence (`TSoftObjectPtr<UWorld>`) vers une map déjà jouée
  pendant la session pointe vers sa copie `/Game/…/UEDPIE_0_L_01`. Les zones des niveaux joués n'étaient plus trouvées dans
  la séquence au retour au menu → `UBoardLevelSequence::GetPackageName` retire toujours le préfixe. N'existe pas en jeu packagé.
- **Échap arrête le PIE** (raccourci de l'éditeur) : tester le retour avec Retour arrière, ou réassigner « Stop » dans
  Editor Preferences > Keyboard Shortcuts.
- **`UButton::InitIsFocusable` est protégé** : impossible de rendre un bouton non focusable depuis une autre classe →
  case « Is Focusable » du WBP + warning `[UI]` si elle est cochée.
- **Widget Reflector** : il ne montre que l'UI. Les zones 3D n'y apparaissent pas, c'est normal ; il sert à trouver un
  widget qui capte la souris (*Pick Hit-Testable Widgets*).
- **`bAutoManageActiveCameraTarget`** : désactivé sur le controller du menu, sinon le moteur peut reprendre la main sur la
  caméra (possession, spectateur). Seul le subsystem choisit la view target.
- **View target = acteur** : le moteur utilise le premier `UCameraComponent` actif de l'acteur. Une zone ne doit avoir
  qu'une caméra (`FocusCamera`).
- **Délégués et widgets gardés en mémoire** : `NativeOnInitialized` une fois (liaison des boutons), `NativeConstruct` à
  chaque `AddToViewport` ; le HUD ne retire jamais les widgets, il les cache (`Collapsed` / `SelfHitTestInvisible`).
- **Nouvelle classe, nouvelle `UPROPERTY` ou fonction dans un header** : fermer l'éditeur et compiler (Live Coding ne suffit pas).

## 11. Questions ouvertes

- Objectifs par niveau dans le panneau (façon Hitman GO) : à définir par les GD.
- Musique différente par écran (titre / sélection / rapprochement) : non demandée, faisable dans le subsystem avec fondu enchaîné.
- Plusieurs chapitres (plusieurs rails / boîtes) : non prévu, la séquence est une liste plate.
- Fin de la séquence : que se passe-t-il après le dernier niveau (retour menu actuel, crédits ?).
