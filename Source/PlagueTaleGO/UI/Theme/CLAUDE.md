# Source/PlagueTaleGO/UI/Theme — Thème de l'interface (tokens, styles, widgets de base)

> Lire d'abord `/CLAUDE.md` (racine), `/Source/PlagueTaleGO/CLAUDE.md` (normes C++) et `UI/CLAUDE.md` (widgets de menu).
> Branche de développement : `feature/ui-theme`. Guide pas à pas pour l'équipe : document partagé « Guide du thème UI — Plague Tale GO »
> (https://claude.ai/artifact/9WP3F4si75tvwpnxrncWsr).

## 1. Principe

UMG n'a pas d'équivalent de la ressource `Theme` de Godot (un style global hérité par l'arbre) : chaque widget porte son
propre style. Le thème est donc construit en **trois couches**, découpées pour que plusieurs personnes itèrent en même temps
sans conflit Git (les `.uasset` ne se fusionnent pas) :

```
1. Tokens   Project Settings > Game > Board UI Theme  → Config/DefaultGame.ini (texte, fusionnable)
            Palette (UI.Color.*)  ·  Rôles de texte (UI.Text.* : police, typeface, taille, espacement, couleur)
                 ▲ référencés par tag (liste déroulante)
2. Styles   Data Assets UI/Styles/ (un fichier par famille)
            UMenuWidgetStyle (lignes) · UMenuButtonStyle · UMenuSliderStyle · UMenuComboBoxStyle · UMenuPanelStyle
            → tokens + brushes propres (9-slice, texture, matériau) + marges
                 ▲ choisis sur chaque instance (Style)
3. Widgets  WBP_MenuButton / Option / Slider / ComboBox (UMenuNavigableWidget) · Board Text · Board Panel
            → appliquent le style dans PreConstruct / SynchronizeProperties : rendu visible dans le Designer
```

Équivalences Godot : tokens = couleurs / polices / tailles d'un `Theme` ; style = *type variation* ; `Style` d'une instance =
`theme_type_variation`. Pas de propagation parent → enfant : chaque widget lit les tokens lui-même.

**Règle de repli partout** : token vide ou inconnu, style vide → le widget garde ce qui est réglé dans son WBP
(token inconnu : warning `[UITheme]` une fois). Rien ne casse si le thème est incomplet.

## 2. Fichiers

```
UIThemeTags.h/.cpp            Tags natifs de base : UI.Color.Text, UI.Color.TextHighlighted, UI.Text.Title / Heading / Body /
                              Button / Caption (valeurs par défaut des styles). Autres tokens : Project Settings > Gameplay Tags
BoardUIThemeTypes.h           FBoardThemeColor (entrée de palette), FBoardTextStyle (rôle de texte)
BoardUIThemeSettings.h/.cpp   UBoardUIThemeSettings (UDeveloperSettings) : Palette, TextStyles ; FindColor / FindTextStyle /
                              FindFont / TintBrush ; OnThemeChanged (éditeur)
BoardUIStyle.h/.cpp           UBoardUIStyle : base abstraite des Data Assets de style (diffuse OnThemeChanged à l'édition)
MenuWidgetStyle.h/.cpp        UMenuWidgetStyle : rôle + couleurs du texte, 3 fonds + teintes, marges, opacité indisponible.
                              Utilisé tel quel par les lignes d'option. ApplyToText / ApplyToBackground (partagés)
MenuButtonStyle.h/.cpp        UMenuButtonStyle : + alignement, couleurs et taille de l'icône, taille minimale
MenuSliderStyle.h/.cpp        UMenuSliderStyle : + FSliderStyle (barre, poignée), couleurs barre / poignée
MenuComboBoxStyle.h/.cpp      UMenuComboBoxStyle : + rôle / couleur de la valeur, FComboBoxStyle, FTableRowStyle, couleurs de la liste
MenuPanelStyle.h/.cpp         UMenuPanelStyle : fond + teinte + marges d'un panneau
BoardTextBlock.h/.cpp         UBoardTextBlock « Board Text » (TextBlock + rôle de texte + couleur), palette UMG > Board
BoardPanel.h/.cpp             UBoardPanel « Board Panel » (Border + UMenuPanelStyle), palette UMG > Board
Hors du dossier : UMenuNavigableWidget (HighlightAnim, PressAnim, Design Preview State, rafraîchissement), widgets Menu* (UI/)
```

## 3. Architecture

- **Résolution** : un widget demande `FindColor(tag)` / `FindFont(tag)` au CDO de `UBoardUIThemeSettings` (recherche linéaire,
  quelques entrées). La police est une référence *soft* (obligatoire en `Config`), chargée à la première utilisation.
- **Teinte d'un fond** : `TintBrush(Brush, Tint, OutlineColor)` copie le brush et remplace sa `TintColor` (et la couleur de
  son contour, `OutlineSettings.Color`, en *Draw As* = Rounded Box) par les couleurs de la palette. Une texture blanche + une
  teinte = un fond recolorable depuis la palette. Un matériau UI reçoit la teinte par son nœud `VertexColor`.
- **Rafraîchissement en direct (éditeur)** : modifier un token (Project Settings) ou un style (Data Asset) diffuse
  `UBoardUIThemeSettings::OnThemeChanged()`. Les widgets s'y abonnent (`AddUObject`, lien faible) dans `NativePreConstruct` /
  `SynchronizeProperties`, Designer compris, et réappliquent leur style. Équivalent Godot : le signal `theme_changed`.
- **Animations** : `UMenuNavigableWidget` lie deux animations optionnelles du WBP par leur nom (`BindWidgetAnimOptional`) :
  `HighlightAnim` (avant au surlignage, arrière à la sortie, en repartant du temps courant) et `PressAnim` (validation d'un
  bouton, changement de valeur au clavier ou par ◀ ▶). Équivalent Godot : un `AnimationPlayer` dans la scène du bouton.
  Écrans (`UMenuScreenWidget`) : `ShowAnim`, en avant à l'ouverture, à l'envers à la fermeture (détails : `UI/CLAUDE.md` § 3).
- **Aperçu des états** : `Design Preview State` (catégorie `UI|Preview`, données éditeur uniquement) force Normal / Highlighted /
  Unavailable dans le Designer.
- **Selectbox** : `UComboBoxString` ne lit sa police et sa couleur de texte qu'à la création de son widget Slate.
  `UMenuComboBoxWidget::RebuildWidget` les pose avant `Super` (`ApplyConstructionProperties`) ; le reste (styles du bouton et
  de la liste, couleurs des entrées) s'applique à tout moment (`ApplyToComboBox`).

## 4. Invariants (ne pas casser)

1. **Aucune couleur ni police réglée à la main dans un WBP de production** : textes fixes = Board Text avec un rôle, fonds de
   panneau = Board Panel avec un style, éléments interactifs = widgets Menu* avec un style. Une valeur manquante = un token à créer.
2. **Les tokens n'existent que dans Board UI Theme** (Project Settings). Le code ne connaît que les tags de `UIThemeTags` comme
   valeurs par défaut ; il ne lit jamais une couleur en dur hors des replis de `UMenuWidgetStyle` (`FallbackTextColor`…).
3. **Le tag d'un token est sa clé** : renommer un tag casse toutes ses références (styles, Board Text) → en créer un nouveau,
   migrer, puis supprimer l'ancien.
4. **Les animations des WBP n'animent pas les couleurs gérées par le style** (texte, icône, fond) : le style les réécrit à
   chaque changement d'état. Transforms, opacité, paramètres de matériau : libres.
5. **Un style est un Data Asset `UBoardUIStyle`** (hérite du rafraîchissement en direct) ; un nouveau type de style en dérive.

## 5. Configuration (dans l'éditeur)

| Où | Réglage |
|---|---|
| Project Settings > Game > Board UI Theme | `Palette` (Token + Color), `Text Styles` (Token, Font, Typeface, Size, Letter Spacing, Color). Valeurs de départ = apparence d'avant le thème (Roboto, gris 0.6 / blanc) |
| Project Settings > Gameplay Tags | Nouveaux tokens sous `UI.Color.` / `UI.Text.` (DefaultGameplayTags.ini) |
| `UI/Fonts/` | `FontFace_<Nom>_<Typeface>` (import du .ttf/.otf) regroupées dans un `Font_<Nom>` (Default Font Family > Typefaces nommés Regular, Bold…) |
| `UI/Styles/` | `DA_ButtonStyle_*` (Menu Button Style), `DA_RowStyle_*` (Menu Widget Style, lignes d'option), `DA_SliderStyle_*`, `DA_ComboBoxStyle_*`, `DA_PanelStyle_*` |
| `WBP_Menu*` (UI/Widgets) | Animations nommées exactement `HighlightAnim` / `PressAnim` (optionnelles) ; `Style` des instances ; `Design Preview State` pour l'aperçu |
| `UI/Debug/WBP_ThemeGallery` | Écran de test : chaque widget Menu* dans chaque état (Design Preview State), chaque rôle en Board Text, un Board Panel par style. Jamais référencé en jeu |
| Textures UI (9-slice) | `Assets/Textures/UI/T_UI_*`, *Texture Group* = UI, *Compression* = UserInterface2D, pas de mips |
| Matériaux UI | `Materials/UI/M_UI_*` / `MI_UI_*`, *Material Domain* = User Interface |

## 6. Recettes

**Ajouter une couleur ou un rôle de texte** (aucun code) : Project Settings > Gameplay Tags > ajouter `UI.Color.<Nom>` ou
`UI.Text.<Nom>`, puis Board UI Theme > `Palette` / `Text Styles` > + avec ce tag. Il apparaît dans toutes les listes déroulantes.

**Changer la police d'un rôle** : importer la police (`UI/Fonts/`), puis Board UI Theme > `Text Styles` > le rôle > `Font` (l'asset
*Font*, pas la *Font Face*) et `Typeface` (nom exact dans le Font, vide = le premier).

**Fond 9-slice** : dans le style, le brush > *Draw As* = **Box**, *Image* = la texture, *Margin* = épaisseur des bords en fraction
de la texture (0.25 = un quart). Teinte depuis la palette : texture claire + `…Tint`.

**Fond ou cadre sans texture** : *Draw As* = **Rounded Box** (rayon 0 = angles droits), *Tint* = remplissage (alpha 0 pour un
cadre seul), *Outline Settings > Width* = épaisseur du contour ; couleurs depuis la palette par `…Tint` et `…Outline`.

**Fond en matériau** : *Image* = une Material Instance (domaine User Interface). Paramètre animé au survol : piste du paramètre
dans `HighlightAnim` sur le widget qui affiche le matériau.

**Nouvelle famille de boutons / lignes / panneaux** : `UI/Styles/` > clic droit > Miscellaneous > Data Asset > la classe de style,
puis la choisir dans `Style` des instances. Slider / selectbox : bouton **Reset … To Engine Default** du Data Asset comme point de départ.

**Animer un bouton** : ouvrir `WBP_MenuButton` (ou un WBP enfant par famille), onglet Animations > `HighlightAnim` (frame 0 = état
normal, fin = état surligné), `PressAnim` (aller-retour court). Pas de piste de couleur sur le texte / l'icône / le fond.

**Animer l'ouverture / la fermeture d'un écran** (pause, écrans du menu, paramètres) : dans le WBP de l'écran, une animation
nommée `ShowAnim` (frame 0 = caché, fin = affiché). La fermeture la joue à l'envers, rien à brancher dans le graph.

**Remplacer un TextBlock par un Board Text dans un WBP** : clic droit sur le TextBlock > Replace With > Board Text (même nom),
puis `Text Style`. Un `BindWidget` de type `UTextBlock` l'accepte sans changement de code.

**Nouveau type de style** (ex. barre de progression) : sous-classe de `UBoardUIStyle` dans ce dossier, appliquée par le widget
dans son `PreConstruct` / `SynchronizeProperties` et dans un abonnement à `OnThemeChanged` (modèle : `UBoardPanel`).

## 7. Journal des décisions

| Date | Décision | Raison |
|---|---|---|
| 08/12/2026 | Thème maison en 3 couches (tokens, styles, widgets), sans CommonUI | Pas de Theme global dans UMG ; CommonUI écarté par l'équipe (06/12) et n'apporte pas de thème global non plus |
| 08/12/2026 | Tokens dans un `UDeveloperSettings` (DefaultGame.ini) plutôt qu'un Data Asset | Texte fusionnable par Git : plusieurs personnes ajustent la palette en même temps ; palette de petite taille |
| 08/12/2026 | Tokens = Gameplay Tags `UI.Color.*` / `UI.Text.*` | Liste déroulante, pas de faute de frappe, ajout sans code |
| 08/12/2026 | Un Data Asset par famille de style | Limite les conflits sur les binaires |
| 08/12/2026 | Pas de verrous LFS (`lockable`) | L'équipe commite avec GitHub Desktop, qui ne sait pas verrouiller : tous les assets seraient en lecture seule |
| 08/12/2026 | Animations = animations UMG nommées dans les WBP (`HighlightAnim`, `PressAnim`), repli sans animation | Expressif (courbes, paramètres de matériau), éditable par toute l'équipe |
| 08/12/2026 | Board Text / Board Panel = sous-classes de TextBlock / Border | Remplacement direct dans les WBP, compatibles avec les `BindWidget` existants |
| 08/12/2026 | `WBP_LevelEnd` migré vers `UMenuButtonWidget` | Sinon hors thème (UButton bruts) |
| 08/12/2026 | Toute l'équipe peut modifier la configuration d'interface (tokens, styles, Designer et animations des WBP) | Choix de l'équipe ; le scripting Blueprint reste aux devs |
| 09/12/2026 | Écrans : animation `ShowAnim` jouée à l'envers à la fermeture, écran caché à la fin | Même règle que les boutons ; voir `UI/CLAUDE.md` § 7 |
| 09/12/2026 | Couleur du contour des brushes (Rounded Box) = token (`…Outline` dans les styles) | Styles sans texture (cadres dorés) sans sortir de la palette |

## 8. Pièges UE rencontrés

- **Référence d'asset dans une propriété `Config`** : une référence directe charge l'asset au démarrage du module → `TSoftObjectPtr`.
- **Police de `UComboBoxString`** : `Font` / `ForegroundColor` sans setter, lus à la création → `RebuildWidget` avant `Super` ;
  après un changement de rôle, rouvrir le WBP / relancer la PIE pour la selectbox.
- **`NativeConstruct` n'est pas appelé dans le Designer**, `NativePreConstruct` et `SynchronizeProperties` oui : c'est là que le
  style s'applique et que l'abonnement au rafraîchissement se fait.
- **Changer le type d'une `UPROPERTY` sous le même nom** fait perdre la valeur enregistrée (les styles d'avant le thème ont perdu
  couleurs et police à re-régler). La déplacer vers une classe parente la conserve (fonds, marges, opacité).

## 9. Questions ouvertes

- Polices définitives, palette, textures et matériaux (GA).
- Flèches ◀ ▶ des lignes d'option : `UButton` stylés dans le WBP, hors thème (les passer en icônes si besoin).
- `WBP_LevelEnd` n'est pas navigable au clavier (pas un `UMenuScreenWidget`) : non demandé.
