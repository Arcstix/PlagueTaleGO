# Entities/Creature — La Créature (le Ver)

> Lire d'abord `/CLAUDE.md` et `/Source/PlagueTaleGO/CLAUDE.md`.
> Pour l'instant, ce fichier ne couvre que le **corps visible** (07/12/2026), le **néon du trajet** et les **points de détection allumés** (11/12/2026). Le reste de la Créature (trajet, détection, poursuite, réapparition) est à documenter ici par sa feature.

## Corps visible

Le corps a deux faces séparées :
- **La règle** (`ACreaturePawn`) : chaque case quittée est bloquée (`AddBodyNode` → `AddNodeBlocker`), puis libérée par `ClearBody()` au retrait.
- **Le visuel** (ci-dessous) : une spline à hauteur de tête suit la tête. Des piques sont posés autour, poussent, puis restent immobiles jusqu'au retrait, où le corps et la tête se désagrègent.

### Fichiers

```
CreatureBodyComponent   Créé dans le constructeur de ACreaturePawn (BodyVisual). Crée le corps au BeginPlay, lui transmet
                        les pas (UBoardSubsystem::OnPawnMoved) et les changements d'état de vie (OnLifeStateChanged)
CreatureBody            ACreatureBody : l'acteur visuel. Spline (Axis), un ISM par mesh de pique, copie de la tête (HeadCopy)
CreatureBodyStyle       UCreatureBodyStyle (Data Asset) : tous les réglages. FCreatureBodySpikeMesh : un mesh possible
```

### Déroulé

1. `BeginPlay` du composant : création de `ACreatureBody` (acteur séparé, à l'origine du monde), puis `Setup(Style, Créature)`.
2. À chaque pas de la Créature (`OnPawnMoved`), `AddStep` est appelé. Au premier pas, il pose un point sur le trou (`Hole Axis Height`). À chaque pas, il ajoute un point « vivant » qui suit la tête (`Axis Height`) jusqu'à la fin du déplacement.
3. Pendant un pas, à chaque Tick : une rangée de `Spikes Per Row` piques tous les `Spacing` cm, jusqu'à `Head Clearance` de la tête. Chaque pique tire ses valeurs dans les intervalles du style, puis pousse en `Grow Duration`.
4. `OnLifeStateChanged` :
   - Active → retirée : `Disintegrate`, c'est-à-dire le paramètre `Dissolve` de 0 à 1 sur les piques et sur une copie de la tête, plus le Niagara. Le corps est vidé à la fin.
   - Retirée → Active : le corps est vidé tout de suite.

### Invariants

1. **Le corps visible ne décide d'aucune règle** : il observe la Créature par ses délégués publics et ne l'appelle jamais. Le blocage des cases reste dans `ACreaturePawn`.
2. **Le corps est un acteur séparé**, parce que `ACreaturePawn::Remove` cache la Créature avant de diffuser `OnLifeStateChanged`. La tête qui se désagrège est une copie : la vraie tête et ses matériaux ne sont jamais modifiés.
3. **Aucun ordre d'appel des délégués n'est supposé** : un pas est fermé soit par le Tick (fin du déplacement), soit par le pas suivant.
4. Tick actif seulement pendant un pas, une pousse ou une désagrégation. Aucune collision (le clic doit atteindre les cases).

### Contrat des assets (GA)

- **Pique** : Static Mesh, pivot à la base, pointe vers **+Z local** (sinon : `Mesh Rotation Offset`). L'orientation dans le monde (360° autour de l'axe) est tirée par le code.
- **Matériaux des piques et de la tête** : paramètre scalaire `Dissolve` (0 = intact, 1 = disparu ; nom réglable dans le style). Sans ce paramètre, ils restent visibles puis disparaissent d'un coup à la fin.
- **Niagara de désagrégation** : effet unique (one-shot), sans paramètre. Il est posé le long du corps tous les `Particles Spacing` cm, et sur la tête.

### Mise en place (éditeur)

1. Créer `Content/Data/Creature/DA_CreatureBody_<Nom>` (clic droit > Miscellaneous > Data Asset > `Creature Body Style`) et remplir `Spike Meshes`.
2. `BP_WormPawn` : composant `BodyVisual` > `Style` = ce Data Asset. Le `Mesh` (racine) est la tête.
3. Régler `Axis Height` à la hauteur de la tête, puis le reste à l'œil en PIE (`Seed` fixe pour comparer deux réglages).

### Recettes

- **Nouvel aspect de corps** : nouveau Data Asset `DA_CreatureBody_<Nom>`, assigné au composant.
- **Nouveau comportement visuel** (ex. supports posés sur les murs proches) : sous-classe de `ACreatureBody` (rendre `virtual` les fonctions nécessaires), choisie dans `Body Class` du composant. Ne pas toucher à `ACreaturePawn`.

### Décisions

- 07/12/2026 : spline + ISM, plutôt que PCG (trop lourd pour une construction progressive en jeu) ou `USplineMeshComponent` (déforme un mesh continu, pas des piques séparés).
- Le corps part du trou du spawn. Cette case est bloquée par le point de spawn, pas par le corps, jusqu'à ce que le spawn soit neutralisé : elle redevient alors praticable (10/12/2026).
- Les piques peuvent déborder des cases (réglage à l'œil, choix GD).
- Ancien visuel du corps (ISM `BodySegments`, un mesh par case, réglages `Body Segment *` de `DA_Entity_Creature`) supprimé le 07/12/2026 : remplacé par ce système.
- Ombre : les Virtual Shadow Maps gardent en cache l'ombre des objets immobiles, et un changement de matériau ne l'invalide pas. Pendant la désagrégation seulement, les piques et la tête passent en `Shadow Cache Invalidation Behavior = Always` pour que l'ombre suive le dissolve, puis reviennent en `Auto`.
- Dissolve : la valeur du bruit doit rester entre 0 et 1 (Noise : Levels 1, Turbulence décoché, Output 0–1, puis Saturate). Sinon, une partie du mesh reste entière et disparaît d'un coup à la fin.

## Néon du trajet (liens)

`ACreaturePathVisual` (trajet visible) dessine aussi un néon rouge par-dessus les traits du plateau, sur chaque lien du trajet
(spawn → `Path[0]` → … → fin), dans son composant `PathLinks`. Il est construit au `Setup` et suit `SetPathVisible`.

Il suit le **chemin prévu** (11/12/2026, demande GP), piloté par `ACreaturePawn::RefreshPathLinks` :
- Créature morte (Waiting / Gone) : **aucun** néon (`HideLinks`) ; il réapparaît à sa réapparition (`SetLifeState` → Active) ;
- patrouille : trajet de patrouille complet (`ShowPatrolLinks`) ;
- poursuite (`Mode == Chase`) : **seulement** le chemin de poursuite restant, de la tête au bout de `ChasePath`
  (`ShowChaseLinks`, reconstruit à chaque appel). Le trajet de patrouille s'éteint, les liens déjà parcourus aussi.
  Deux couleurs (11/12/2026, demande GP) : les liens de son prochain tour (`ChaseSpeed` premiers liens ; pendant son tour,
  `StepsLeft`) en **rouge** (`PathLinks`), ceux des tours suivants en **rouge orangé** (`PathLinksLater`, copie dynamique de
  `Path Link Material` avec `Chase Later Link Color` dans le paramètre `Chase Later Link Color Parameter` = `NeonColor`).
  Les couleurs glissent à la fin de chacun de ses tours (`FinishTurn` → `RefreshPathLinks`).
- Rappelé : début de poursuite (`FinishDetecting`), début de tour en Chase (chemin redessiné ou prolongé jusqu'au joueur),
  chaque pas en Chase (`OnStepFinished`), `SetLifeState` (mort : néon éteint ; réapparition : trajet de patrouille).

- Positions : `ABoard::GetLinkTransform` (même trait que le Board), mesh : `ABoard::GetLinkMesh`.
- Réglages dans `DA_Entity_Creature` : `Path Link Material` (vide = pas de néon), `Path Link Thickness Scale` (1.15),
  `Path Link Z Offset` (0.25 cm). Gardés **sous** le néon blanc du joueur (1.3 / 0.5 cm) pour que celui-ci reste visible au-dessus.
- Matériau : `MI_LinkNeonCreature`, enfant de `MI_LinkNeon` qui ne surcharge que `NeonColor` (rouge) : les autres réglages sont hérités.
  Généré et assigné par `Scripts/Python/create_creature_link_neon_material.py`. Le code met `PerInstanceCustomData[0] = 1`.

## Points de détection allumés

Les cubes des points de détection (`DetectionCubes` de `ACreaturePathVisual`) passent du matériau orange au rouge lumineux
à la fin du **premier tour** de la Créature, et le restent toute la partie (11/12/2026, prototype, demande GP).
- `Setup` s'abonne à `ACreaturePawn::OnTurnFinished` ; `HandleCreatureTurnFinished` change le matériau puis se désabonne.
- Réglage : `DA_Entity_Creature > Detection Point Active Material` (vide = ils restent orange).
- Matériau : `MI_DetectionPointNeon`, enfant de `MI_LinkNeon` (rouge, `GlowIntensity` 4), généré et assigné par
  `Scripts/Python/create_detection_point_neon_material.py`. Le code met `PerInstanceCustomData[0] = 1` sur ces cubes.
- **Objets du niveau** (depuis le 10/12/2026, les cubes n'ont plus de matériau : les points de détection sont marqués par
  des objets posés à la main, ex. les Boolean autour des cases dans L_09) : le LD leur applique `MI_DetectionPointGlow`
  (ou une autre instance de `M_DetectionPointGlow`). Au même moment, `LightDetectionPointObjects` parcourt les meshes du niveau,
  garde les emplacements dont le matériau descend de `DA_Entity_Creature > Detection Point Glow Material`, leur crée une copie
  dynamique (MID) et met `DetectionActive` à 1 (Base Color → rouge, Emissive rouge qui pulse). Aucun tag, l'asset n'est pas modifié.
  Matériau généré et assigné par `Scripts/Python/create_detection_point_glow_material.py`, qui copie aussi `NeonColor` et
  `GlowIntensity` de `MI_LinkNeonCreature` dans `GlowColor` / `GlowIntensity` (même rouge que le trajet ; relancer le script après une retouche du néon).
  Limite : le matériau ne dit pas à quelle Créature appartient un objet ; avec plusieurs Créatures, chacune les allume et les éteint tous.
- **Mort** (11/12/2026) : quand la Créature quitte l'état Active (`OnLifeStateChanged` → Waiting ou Gone), `SetDetectionPointsLit(false)`
  remet les cubes sur `Detection Cube Material` et `DetectionActive` à 0 sur les objets. Elle se rallume à la fin du premier
  **vrai** tour de sa vie suivante. Piège : `StartTurn` diffuse aussi `OnTurnFinished` après un `Remove`, pendant les tours
  où elle est morte et au tour où elle réapparaît (`Spawn`) : `HandleCreatureTurnFinished` ignore ces tours
  (`!IsActive()` et `bIgnoreNextTurnFinished`).
- **Poursuite** (11/12/2026, demande GP) : au passage en Chase (`FinishDetecting`), `ACreaturePathVisual::HandleChaseStarted`
  éteint les points (cubes et objets). `HandleCreatureTurnFinished` ne les rallume jamais en Chase. La poursuite ne finit
  qu'à la mort : tout revient alors à l'état de base (néon de patrouille, points rallumés à la fin du premier vrai tour suivant).

## Signe d'alerte des cases de la prochaine détection

Pendant le tour où la zone de détection est affichée, chaque case de la zone porte **4 gros traits rouges en arc**
autour d'elle, qui clignotent (13/12/2026, demande GP, d'après une capture du jeu). Feedback seul.
- `ACreaturePathVisual::ShowDetectionZone` ajoute un plan à plat par case dans `ZoneAlertMarks` (ISM, plan du moteur,
  même orientation partout), `HideDetectionZone` les retire. Pas de clignotement par le code : le matériau s'anime seul.
- Matériau `M_DetectionAlertMarks` (Unlit, Additive, nœud Custom), généré par `Scripts/Python/create_detection_alert_material.py`,
  chargé par son chemin si `Detection Alert Material` est vide. Script relançable : il reconstruit le graphe sur place.
  Réglages de forme dans une instance : `DashCount` (4), `DashFill` (0,6), `Radius` (0,8), `Thickness` (0,08),
  `RotationSpeed` (0 = immobile), `DashRotation` (degrés, 0 = traits sur les diagonales de la case), `BlinkRate` (1,5 / s), `BlinkDuty` (0,55 du cycle allumé), `BlinkAmount`
  (1 = éteints entre deux), `AlertColor`, `AlertIntensity`.
  Historique du 13/12/2026 (demandes GP) : traits de rayon et de longueur au hasard ; puis (« pas très rond ») anneau de
  12 pointillés réguliers qui tourne, bords nets (`fwidth`) ; puis **4 gros traits fixes, centrés sur les diagonales de la
  case, qui clignotent ensemble**. Le plan n'est plus tourné au hasard par case (les espaces tombent sur les liens).
  L'angle des traits est mesuré depuis l'axe X du **monde**, retrouvé dans le matériau par les dérivées écran
  (`ddx` / `ddy` de la position monde et des UV) : la rotation du plan n'a aucun effet sur eux.
- Réglages : `DA_Entity_Creature` > Creature|Visuals > `Detection Alert Marks` (case), `Detection Alert Material`,
  `Detection Alert Cell Fill` (0,8 case), `Detection Alert Z Offset` (2 cm).
- Cubes clignotants de la zone (`ZoneCubes`) **retirés** le 13/12/2026 (demande GP) : seul ce signe montre la zone.
  `Detection Zone Cubes` (case, décochée par défaut) les remet ; `Detection Zone Material` était vide, ils s'affichaient
  donc avec le matériau par défaut du moteur.

## Signe de danger avant la réapparition

Pendant le tour qui précède sa réapparition, un **panneau de danger** (triangle rouge, point d'exclamation, pulsation)
flotte au-dessus de son trou (13/12/2026, demande GP ; **signe provisoire**). Feedback seul.
- Quand : `LifeState == Waiting` et `RespawnCountdown == 0` (elle sort au prochain tour ennemi, dans `TickRespawn`).
  `ACreaturePawn::UpdateSpawnWarning` est appelée par `TickRespawn` (compte à rebours qui tombe à 0), `SetLifeState`
  (retirée avec un délai de 0 : signe tout de suite ; `Spawn` ou Gone : caché) et `EndPlay`.
- Affichage : `ACreaturePathVisual::ShowSpawnWarning` / `HideSpawnWarning`, composant `SpawnWarningSign`
  (`UMaterialBillboardComponent`, toujours face à la caméra ; dans `ACreaturePathVisual` car la Créature est cachée
  pendant qu'elle attend). Élément ajouté au `Setup`.
- Matériau `M_SpawnWarningSign` (Unlit, Translucent, nœud Custom), généré par `Scripts/Python/create_spawn_warning_material.py`,
  chargé par son chemin si `Spawn Warning Material` est vide. Réglages de forme dans une instance : `Thickness`, `Corner`,
  `FillOpacity`, `PulseSpeed`, `PulseAmount`, `WarningColor`, `WarningIntensity`.
- Réglages : `DA_Entity_Creature` > Creature|Visuals > `Spawn Warning` (case), `Spawn Warning Material`,
  `Spawn Warning Size` (70 cm), `Spawn Warning Height` (150 cm au-dessus de la case du trou).

## Caméra pendant la poursuite

Léger tremblement + zoom de la caméra du plateau pendant **toute** la poursuite (11/12/2026, demande GP), arrêtés en douceur
dès qu'elle n'est plus en Chase (mort, destruction). `ACreaturePawn::UpdateChaseCameraImpact` (appelé au passage en Chase,
dans `SetLifeState` et `EndPlay`) demande l'effet au rig : `ABoardCameraRig::StartImpact(this, …)` / `StopImpact(this)`.
- Le rig l'applique **par-dessus** la pose (décalage relatif de la caméra + FOV) : le comportement caméra n'est pas touché.
  Une demande par source : avec plusieurs Créatures, l'effet dure tant qu'au moins une poursuit.
- Réglages : `DA_Entity_Creature` > Creature|Camera > `Chase Camera Impact` (`FBoardCameraImpact` : Delay, Blend In / Out Time,
  Shake Amplitude / Frequency, Zoom FOV 4°). Ce zoom vaut pendant l'aspiration ; ensuite, pour le reste de la poursuite,
  `Chase Camera Zoom After Detection` (2°). Passage déclenché par `HandleDetectionEffectFinished` (dernier effet fini) ;
  le rig fait glisser le zoom vers la nouvelle valeur (`StartImpact` rappelé pendant l'effet = réglages mis à jour sans relance).
- Tremblement plus fort au moment de la détection (12/12/2026, demande GP) : pendant l'aspiration (joueur ou trace trouvés),
  l'amplitude est `Chase Camera Shake During Detection` (9 cm, contre 3 cm pour le reste de la poursuite), puis elle glisse
  vers celle de `Chase Camera Impact`, comme le zoom.

## Vignette de poussière pendant la poursuite

Vignette faite de grains de poussière bleus et gris (comme la trace du joueur) sur les bords de l'écran, **uniquement**
pendant la poursuite (11/12/2026, demande GP). Pas de teinte rouge ; grains très petits, aucun au centre.
**Direction** (12/12/2026, demande GP) : la vignette est l'image de la poussière du joueur aspirée par la Créature. Ses grains
filent à l'écran **du joueur vers la Créature** (Créature à droite du joueur = grains vers la droite ; devant, derrière, idem),
étirés dans ce sens, plus nombreux sur le bord vers lequel ils partent. Une partie des grains (couche à part, plus rapide)
avance en **zigzag saccadé** (écart brusque sur le côté, court arrêt, écart de l'autre côté) pour un effet plus effrayant.
Sous les grains, un **voile bleu** très léger (dégradé vers les bords, plus marqué côté aspiration ; 12/12/2026, demande GP).
`ACreaturePawn::UpdateChaseVignette` (appelé au début de `UpdateChaseCameraImpact`, donc aux mêmes moments) la demande au rig :
`ABoardCameraRig::StartVignette(this, …, Joueur, this)` / `StopVignette(this)`. Une demande par source, fondu à l'entrée et à la sortie.
- Direction : `ABoardCameraRig::UpdateVignetteFlow`, à chaque image : écart Créature − joueur projeté sur les axes droite / haut
  de la caméra (sans perspective : marche même si l'un est hors champ), lissé (`Direction Blend Speed`). Le rig cumule
  lui-même le décalage des grains (`FlowOffset`, `FlowDistance`) : un changement de direction ne fait pas sauter l'image.
- Rendu : matériau post-process ajouté aux `WeightedBlendables` de la caméra du rig (retiré quand la vignette est éteinte).
  Les grains sont calculés dans le matériau, dans un nœud Custom (HLSL) : grille à l'écran qui glisse + hash (un grain au hasard
  par cellule), plus une grille tournée dans le sens de l'aspiration pour les grains en zigzag (voies voisines testées en boucle).
  Matériau `M_PP_DustVignette`, généré par `Scripts/Python/create_dust_vignette_material.py`, chargé par son chemin
  (remplaçable : rig > `Camera|Effects` > `Vignette Material`). Ancien matériau (grille polaire) : les nouveaux paramètres
  sont ignorés, les grains restent aspirés vers l'extérieur ; le supprimer puis relancer le script.
- Réglages : `DA_Entity_Creature` > Creature|Camera > `Show Chase Vignette`, `Chase Vignette` (`FBoardCameraVignette` :
  couleurs A / B, opacité, `Grain Density` 115 (plus grand = plus petits), `Grain Size` 0,2, `Aspiration Speed` 0,3
  (hauteurs d'écran par seconde), `Grain Stretch` 1,8, `Toward Side Boost` 0,5, `Direction Blend Speed` 3,
  `Zigzag Share` 0,35, `Zigzag Amplitude` 3 (cellules), `Zigzag Rate` 7 (changements de sens par seconde),
  `Radius` (début des grains), `Softness`, `Edge Coverage` 0,2 (0,6 avant le 12/12/2026 : trois fois moins de grains), voile `Haze Color` / `Haze Opacity` 0,15 / `Haze Radius` 0,6 /
  `Haze Softness` 0,8, fondus).
- Abandonné le même jour : vignette rouge + particules Niagara attachées à la caméra (grosses, mobiles, visibles au centre).
- Remplacé le 12/12/2026 : grille polaire, grains aspirés vers l'extérieur de l'écran, sans direction.

## Souffle de la Créature (inspiration, vague, joueur marqué)

Feedback inspiré du souffle de la créature de *A Plague Tale: Resonance* (12/12/2026, demande GP). **Sign & feedback
uniquement : aucune règle ne change** (le couvert de la référence a été écarté). Trois moments de la détection :
1. **Inspiration** (tour d'alerte, quand la zone clignote) : `ShowUpcomingDetectionZone` → `SetInhaleVignette(true)` →
   `ABoardCameraRig::StartVignette(this, DetectionInhaleVignette, Joueur, this)` : un simple **liseré gris** tout au bord
   de l'écran, pas une vraie vignette (retour GP du 12/12/2026 : « juste un détail, totalement gris ») : grains gris lents
   vers elle (`Radius` 0,95, `Edge Coverage` 0,15), voile gris léger (0,08 à partir de 0,9), bords à peine plus sombres
   (`DarkOpacity` 0,25 à partir de 0,85), montée lente (1,5 s). Couleurs `Dust Color A / B` et `Haze Color` grises.
   Au passage en poursuite, la vignette prend d'un coup les couleurs bleues de la poursuite (masqué par la vague). Éteinte par `HideUpcomingDetectionZone` (début de la détection,
   `Spawn`, `Remove`) et `EndPlay`. Même source (`this`) que la vignette de poursuite : si la détection lance la
   poursuite, `StartVignette` la reprend dans la même image (pas de fondu), l'obscurité glisse vers 0 (`DarkBlendSpeed`).
2. **Vague** (au moment de la détection, `PlayDetectionParticles` → `PlayDetectionWave`) :
   `ABoardCameraRig::PlayVignetteWave(FBoardCameraVignetteWave, Joueur, this)`. Pendant `Duration` (2,6 s), des grains
   étirés filent vers elle **sur les bords** de l'écran (à partir de `EdgeRadius` 0,6, fondu `EdgeSoftness` 0,4 ; rien au
   centre), chaque voie à sa vitesse (`SpeedSpread`), de plus en plus vite au plus fort, et les bords foncent. Bleue si
   elle trouve le joueur ou une trace, grise et à peine visible sinon (`DetectionWaveEmptyColor`, `DetectionWaveEmptyScale` 0,2),
   même règle que les particules. Retour GP du 12/12/2026 (« beaucoup trop violent ») : la vague traversait tout l'écran
   (Opacity 0,8, Coverage 0,35, DarkOpacity 0,35, à vide × 0,6) ; maintenant bords seulement, Opacity 0,45, Coverage 0,2,
   DarkOpacity 0,2.
   Joue avec ou sans vignette en cours (indépendante de `VignetteAmount`).
3. **Joueur marqué** : quand la détection attrape le joueur lui-même (`bChaseTargetIsPlayer`), `UpdatePlayerMark(true)` :
   Niagara attaché au joueur, centré sur la boîte de ses meshes visibles, rotation et échelle absolues. Bouffée
   (`PlayerMarkDetectionRate` pendant `PlayerMarkBurstTime`), puis scintillement faible (`PlayerMarkChaseRate`) pendant
   toute la poursuite, y compris une poursuite lancée par une trace. Arrêté (`Deactivate`, extinction douce) dès qu'elle
   n'est plus en Chase : `UpdatePlayerMark()` est appelée par `UpdateChaseCameraImpact`.
- Rendu des deux premiers : même matériau que la vignette (`M_PP_DustVignette`) : couches « obscurité » et « vague »
  ajoutées dans `Scripts/Python/create_dust_vignette_material.py`. **Ancien matériau : supprimer `M_PP_DustVignette` puis
  relancer le script**, sinon ni l'obscurité ni la vague n'apparaissent.
- Niagara `NS_PlayerMarked` (`/Game/FX/`), chargé par son chemin si `Player Mark Particles` est vide (le Data Asset n'a pas
  besoin d'être modifié). Contrat : paramètres User `SparkleRate` (Float, particules/s), `SparkleColor` (Linear Color),
  `BodySize` (Vector, taille du corps en cm, monde) ; espace local ; particules qui finissent seules.
  Contenu (créé le 12/12/2026, sans script) : émetteur `Sparkles` (modèle Minimal, CPU, Local Space), Spawn Rate =
  `User.SparkleRate`, Initialize Particle (durée de vie 0,5–1,3 s, couleur = `User.SparkleColor`, taille 2–5 cm),
  Shape Location en boîte de taille `User.BodySize`, Scale Color : alpha qui scintille et s'éteint avec l'âge
  (expression), matériau `DefaultSpriteMaterial`.
- Réglages : `DA_Entity_Creature` > Creature|Camera > `Detection Inhale Vignette` (`FBoardCameraVignette`, valeurs par
  défaut dans le constructeur de `UCreatureEntityType`), `Detection Wave` (`FBoardCameraVignetteWave`), `Detection Wave
  Empty Color / Scale` ; Creature|Visuals > `Player Mark*` (Particles, Color, Detection Rate 120, Burst Time 3 s, Chase Rate 12).

## Double du joueur aspiré

Quand la détection trouve **le joueur ou une trace** (passage en poursuite, dans `FinishDetecting`),
`ACreaturePawn::PlayPlayerGhost` crée un `APlayerAspirationGhost` (13/12/2026, demande GP) : une copie translucide du
personnage, **collée** au joueur (`RestOffset` 3 cm vers la Créature) pendant **toute la poursuite**. Par moments, une
**secousse brève** : il tremble fort et se fait tirer vers la Créature (`BurstPull`), puis revient. Le joueur semble
aspiré ; on doit pouvoir confondre le double et le personnage. Feedback seul.
- Secousses : une à l'apparition, puis une tous les `BurstInterval` (3,5 s ; 0 = seulement la première) ; une nouvelle
  détection pendant la poursuite en relance une (`PlayBurst`). Force en demi-sinus sur `BurstDuration` (0,5 s) :
  tremblement de `RestShakeAmplitude` (2,5 cm, permanent) à `ShakeAmplitude` (9 cm), bruit de Perlin sur 3 axes.
- Fin : `UpdatePlayerGhost` (appelée par `UpdateChaseCameraImpact`, donc aussi à la mort et dans `EndPlay`) appelle
  `StopAndFade` dès qu'elle n'est plus en Chase : fondu `FadeOutTime` puis destruction.
- Copie : les meshes **visibles** du joueur au moment de l'apparition, mêmes positions par rapport à l'acteur, matériau
  translucide partout (une seule copie dynamique). Static Mesh copiés tels quels ; Skeletal Mesh copiés en **Poseable
  Mesh**, pose recopiée à chaque Tick. Ni collision ni ombre. Le double suit le joueur s'il bouge.
- Matériau `M_PlayerGhost` (Translucent, Default Lit, Surface ForwardShading, Used with Skeletal Mesh), généré par
  `Scripts/Python/create_player_ghost_material.py`, chargé par son chemin si `Material` est vide. Paramètres : `GhostColor`,
  `GhostOpacity`, `GhostEmissive` (envoyés par le code), `GhostRoughness` (instance).
- Réglages : `DA_Entity_Creature` > Creature|Visuals > `Player Ghost` (case) et `Player Ghost` (`FPlayerAspirationGhostSettings` :
  Color (0,075 ; 0,3 ; 1), bleu de la poussière du joueur, et Emissive Strength 1,5 (lueur = Color × 1,5) ; avant
  le 13/12/2026 : blanc du personnage (0,8 ; 0,8 ; 0,82), sans lueur réglable ; Opacity 0,1 (à peine visible ; 0,3 avant le 13/12/2026), Fade In 0,15 s, Fade Out 0,5 s, Rest Offset 3 cm, Burst Pull 10 cm, Burst Duration 0,5 s,
  Burst Interval 3,5 s, Shake Amplitude 9 cm, Rest Shake Amplitude 2,5 cm, Shake Frequency 30 ; renforcées deux fois
  le 13/12/2026 : 4 cm / 0,3 cm / 2 s, puis 6 cm / 1,5 cm / 2 s).
- Première version (même jour, remplacée) : double décalé de 8 cm, aspiré sur 60 cm puis effacé en 2,4 s.

## Arrêt sur image et joueur qui penche (détection)

Pour donner du poids au souffle quand il trouve le joueur ou une trace (13/12/2026, demande GP). Feedback seul. Pas
d'arrêt sur image pendant une détection à vide.
- **Arrêt sur image** : `PlayDetectionParticles` → `PlayDetectionHitStop` (avant de lancer les effets) :
  `UGameplayStatics::SetGlobalTimeDilation(Detection Hit Stop Time Dilation, 0,05)` pendant `Detection Hit Stop
  Duration` (0,2 s réelles), puis retour à 1 (`EndDetectionHitStop`, aussi dans `EndPlay`). Le timer est compté en
  temps ralenti : durée × dilatation. Tout le jeu est ralenti (particules, vague, caméra, pions).
- **Le joueur penche vers elle** : `UpdatePlayerLean` (appelée au début de `UpdateDustShake`, donc aux mêmes moments,
  et par `SetInhaleAspiration`) demande `APlayerPawn::StartAspirationLean(this, Force)`, puis `StopAspirationLean` :
  - force 1 tant que `ActiveDetectionEffects > 0` (le gros tremblement de la poussière) ;
  - sinon `Chase Lean Strength` (0,3) pendant toute la poursuite ;
  - sinon `Inhale Lean Strength` (0,2) pendant la pré-aspiration (timer `InhaleAspirationTimer` actif) ;
  - sinon rien. Le joueur glisse d'une force à l'autre (`Blend In / Out`). Aussi en poursuite et en pré-aspiration
    depuis le 13/12/2026 (demande GP : « beaucoup moins grande » que pendant l'aspiration) ; il peut donc se déplacer
    en penchant (le code C++ ne tourne pas le joueur pendant un déplacement ; si un BP le fait, le conflit vient de là). Côté joueur : rotation de l'acteur autour de ses pieds, vers la Créature,
  avec un tremblement (Perlin) et des à-coups de résistance (redressement rapide en demi-sinus à chaque cycle) ;
  rotation de repos remise exactement à la fin. Visuel seul. Le Tick du joueur reste actif tant qu'un effet est en cours
  (`IsMoving() || bRefusedShaking || bLeaning`).
- Réglages : `DA_Entity_Creature` > Creature|Visuals > `Detection Hit Stop` (case, durée, dilatation),
  `Player Aspiration Lean` (case), `Chase Lean Strength`, `Inhale Lean Strength` ; `BP_PlayerPawn` > Board|Feedback > `Aspiration Lean *` (Angle 12°, Blend In 0,25 s,
  Blend Out 0,5 s, Resist Interval 0,7 s, Resist Amount 0,6, Resist Share 0,25, Tremble Amount 0,2, Tremble Frequency 9).
- Hypothèse : le pivot du pion joueur est à ses pieds (posé sur la case par `SnapToNode`). Sinon, il pivote autour de
  son centre : réduire l'angle.

## Caméra à l'apparition

À chaque réapparition (`ACreaturePawn::Spawn`, elle sort de son trou), effet ponctuel de la caméra (11/12/2026, demande GP) :
gros tremblement + petit zoom + légère rotation vers elle, via `ABoardCameraRig::PlayPulse(FBoardCameraPulse, position de la Créature)`.
Pas au lancement du niveau : elle y est déjà active, `Spawn` n'est pas appelé.
- Le rig additionne cet effet et l'effet maintenu de la poursuite, puis applique le total une fois (`ApplyCameraEffects` :
  position relative, FOV, rotation). La pose et le comportement caméra ne sont pas touchés.
- Réglages : `DA_Entity_Creature` > Creature|Camera > `Spawn Camera Pulse` (Duration 0,9 s, Rise Time 0,06 s,
  Shake Amplitude 10 cm, Shake Frequency 22, Zoom FOV 3°, Zoom Rise Time 0,45 s et Zoom Duration 2,2 s
  (le zoom et la rotation ont leur propre rythme, plus lent que le tremblement), Focus Strength 0,3, Max Focus Angle 6°), `Spawn Camera Pulse` (case à cocher).

## Aspiration (particules de détection)

À chaque détection, chaque case de la zone envoie des particules vers la Créature (`ACreaturePawn::PlayDetectionParticles`).
Depuis le 11/12/2026 (demande GP), la couleur dépend du **résultat global** : toute la zone en bleu si le joueur ou une trace
est dans la zone, toute la zone en gris sinon (avant : choix case par case).
- Niagara : `Detection Particles Found` / `Detection Particles Empty` (vide = Found pour les deux), dans `DA_Entity_Creature`.
  Les deux = `NS_CreatureBreath` depuis le 13/12/2026 (avant : `NS_CreatureDetection`, gardé tel quel).
- **Souffle façon Resonance** (13/12/2026, demande GP : plus proche de la séquence étudiée, où des milliers de grains fins
  filent en traînées vers la créature, comme un vent) : `NS_CreatureBreath` est une copie de `NS_CreatureDetection` retouchée
  avec le bridge Niagara, sans script. Grains bien plus fins (1,5–3,5 cm au lieu de 6–12) et plus nombreux (Spawn Rate
  200 × force, avant 50), nés au ras du sol (cylindre 70 × 180 cm à partir de la case, avant 100 × 1000 cm centré),
  alignés sur leur vitesse et étirés quand ils accélèrent (*Scale Sprite Size by Speed*, jusqu'à × 6 en longueur à
  900 cm/s), attraction plus forte (250, avant 50 ; vitesse max 1400), léger remous (*Curl Noise Force* 150), apparition et
  extinction douces (Scale Color, alpha en expression), sans ombre. Contrat inchangé (`TargetPosition`, `ParticleColor`,
  `AspirationStrength`). Retour en arrière : remettre `NS_CreatureDetection` dans les deux champs.
- **Détection plus marquée que les petites aspirations** (13/12/2026, demande GP) : les deux champs de détection
  = `NS_CreatureDetectionBreath`, copie de `NS_CreatureBreath` ; les petites aspirations (poursuite, tour d'alerte) gardent
  `NS_CreatureBreath` via `Mini Aspiration Particles` (vide = chargé par son chemin). Changements : **tourbillon en
  entonnoir** autour de la tête (*Vortex Velocity* 320, origine = `User.TargetPosition`, axe Z monde, rayon 700),
  grains plus gros (2,5–5 cm) et plus lumineux (Scale RGB × 2,5), plus nombreux (Spawn Rate 260 × force), traînées
  plus longues (× 9 à 1100 cm/s), attraction 350, vitesse max 1800, remous réduit (Curl Noise 70 : flux plus net),
  alpha tenu plus longtemps. Retour en arrière : remettre `NS_CreatureBreath` dans les deux champs.
- Couleur envoyée par le code dans le paramètre User `ParticleColor` (Linear Color, nom réglable : `Detection Particles Color Parameter`),
  valeurs `Detection Particles Found Color` (bleu) / `Detection Particles Empty Color` (gris).
- Contrat Niagara : déclarer `User.ParticleColor` et le brancher sur la couleur des particules (Initialize Particle > Color).
  Sinon le Niagara garde sa propre couleur.
- Force (11/12/2026, demande GP) : Float `User.AspirationStrength` (nom : `Detection Particles Strength Parameter`),
  `Detection Particles Found Strength` 1,5 (beaucoup plus fort quand elle trouve le joueur ou une trace),
  `Detection Particles Empty Strength` 0,06 (plus faible), soit un écart ×24 (12/12/2026, retour GP : quantité
  divisée par 4, avant 6 / 0,25 ; réglé dans le Data Asset, pas dans le Niagara, partagé avec la petite aspiration de la poursuite) (élargi deux fois le 11/12/2026 : 2,5 / 0,7, puis 4 / 0,4). Côté Niagara : multiplier la quantité de particules
  (Spawn Rate / Spawn Burst Instantaneous > Spawn Count) et, au choix, leur vitesse par ce paramètre. Sinon : aucun effet.
- Tremblement (11/12/2026) : toutes les traces de poussière bleue du joueur tremblent pendant l'aspiration, même hors
  de la zone, à deux niveaux bien distincts, calculés par `ACreaturePawn::UpdateDustShake` :
  - **gros** (`Detection Dust Shake Amplitude`, 10 cm) pendant toute l'aspiration, **seulement si elle aspire le joueur
    et/ou une trace** (aspiration à vide : rien) : du lancement des effets au `OnSystemFinished` du dernier
    (compteur `ActiveDetectionEffects`, compté seulement dans ce cas). Les Niagara d'aspiration doivent donc finir seuls (pas de boucle infinie) ;
  - **moyen** (`Chase Dust Shake Amplitude`, 3 cm) pendant toute la poursuite (`Mode == Chase`) ;
  - **aucun** dès que la Créature n'est plus active (mort), en patrouille, et dans `EndPlay`.
  Transitions en `Dust Shake Blend Time`. `UpdateDustShake` est rappelé à chaque changement : `SetLifeState`, `FinishDetecting`,
  fin d'un effet. Envoyé par `UBlueDustTrailComponent::SetTrailShake(this, …)` : avec plusieurs Créatures, la plus forte demande gagne. Contrat côté
  `NS_BlueDust` : paramètre User `DustShake` (voir `BlueDust/CLAUDE.md` § 7).

- **Fin à la fin du tour du joueur** (13/12/2026, demande GP) : la pré-aspiration (mini-aspiration blanche + vignette
  d'inspiration) et l'aspiration de la détection s'arrêtent dans tous les cas quand le joueur a fini son tour.
  `ACreaturePawn::HandleGameFlowStateChanged` (abonnée à `UGameFlowSubsystem::OnStateChanged` dans `BeginPlay`,
  désabonnée dans `EndPlay`) appelle `StopAspirationsAtTurnEnd` au passage à `UEnemyTurnState` : effets coupés net
  (`DeactivateImmediate`, particules en vol comprises ; liste `DetectionEffects`), vignette d'inspiration en fondu,
  `ActiveDetectionEffects` remis à 0 (fin du gros tremblement et du zoom de l'aspiration). `OnStateChanged` est diffusé
  avant `Enter()` : une détection lancée dans ce tour ennemi n'est pas coupée. La petite aspiration de la poursuite
  n'est pas touchée.

### Petite aspiration pendant la poursuite

Pendant **toute** la poursuite (11/12/2026, demande GP), une aspiration bien plus faible que celle de la détection,
inspirée de l'aspiration à vide (même Niagara `Detection Particles Empty` ; couleur : `Chase Aspiration Color`, bleu de la trace du joueur depuis le 12/12/2026, avant gris), sur une zone plus courte :
devant, à droite et à gauche de la tête, `Chase Aspiration Range` cases (1). Relancée en boucle par un timer
(`Chase Aspiration Interval`, 2 s ; le 12/12/2026 : 1 s, puis 3 s, puis 1,5 s, puis 2 s), cible = la tête à chaque salve, force `Chase Aspiration Strength` (0,06, avant 0,08 ; à vide : 0,25), `Chase Aspiration Effects Per Cell` effets par case (2 : plus de particules sans plus de force).
- `ACreaturePawn::UpdateChaseAspiration` (appelée au début de `UpdateChaseCameraImpact`, donc aux mêmes moments que la
  vignette) lance le timer au passage en Chase et l'arrête **uniquement** quand elle n'est plus en Chase (mort, `EndPlay`) ;
  les effets encore en vie sont alors désactivés.
- Ces effets ne comptent pas dans `ActiveDetectionEffects` : ni gros tremblement de la poussière, ni zoom de l'aspiration.
- **Condensée vers elle** (13/12/2026, demande GP) : chaque effet part d'un point entre sa case et la tête
  (`Chase Aspiration Spawn Pull` 0,4 : 0 = la case, 1 = la tête) et sa zone d'apparition est réduite
  (`Chase Aspiration Spread` 0,35) : le composant est créé à cette échelle, et *Shape Location* du Niagara applique
  l'échelle du propriétaire (avec `NS_CreatureBreath` : cylindre 70 × 180 cm → 25 × 63 cm). La taille des particules ne change pas.
- Réglages : `DA_Entity_Creature` > Creature|Visuals > `Chase Aspiration`, `Chase Aspiration Range / Strength / Effects Per Cell / Interval / Color / Spawn Pull / Spread`.
- Code commun : `SpawnMiniAspiration(Couleur, Liste d'effets)` (une salve) et `DeactivateMiniAspiration` (arrêt), partagés
  avec la mini-aspiration blanche du tour d'alerte (ci-dessous).

### Mini-aspiration blanche du tour d'alerte

Pendant le tour où la zone de détection clignote (avant la détection), la **même** petite aspiration que la poursuite,
mais **blanche** (13/12/2026, demande GP). Feedback seul.
- `ShowUpcomingDetectionZone` → `SetInhaleAspiration(true)` : timer `InhaleAspirationTimer`, une salve tout de suite puis
  toutes les `Chase Aspiration Interval` secondes (`PlayInhaleAspirationBurst` → `SpawnMiniAspiration(Inhale Aspiration Color, …)`).
- `HideUpcomingDetectionZone` (début de la détection, `Spawn`, `Remove`) et `EndPlay` → `SetInhaleAspiration(false)` :
  timer coupé, effets encore en vie désactivés (les particules déjà nées finissent leur vie).
- Reprend tous les réglages `Chase Aspiration *` (zone, force, effets par case, Spawn Pull, Spread, intervalle), même si
  `Chase Aspiration` est décoché. Réglages propres : `DA_Entity_Creature` > Creature|Visuals > `Inhale Aspiration` (case)
  et `Inhale Aspiration Color` (blanc).

### Poussière du joueur aspirée pendant la poursuite

Pendant **toute** la poursuite (12/12/2026, demande GP), des petites traînées de la poussière de la **trace** **suivent le
chemin de cases** (les liens) vers la tête, comme l'aspiration de la détection part des cases. Deux mouvements distincts :
- **joueur** : la poussière émane de son corps et part vers la Créature à **vitesse constante**, sans effet d'aspiration,
  et s'efface après `Chase Player Dust Travel` cm (0 = jusqu'à la tête) ;
- **traces au sol** : nettement **aspirées** (lentes au départ, happées en arrivant à la tête).
Versions abandonnées le même jour : Niagara d'aspiration attaché au joueur (trop proche de l'aspiration de la Créature),
traînée en courbe directe joueur → tête, puis traînées du joueur aspirées (« trop effet aspiration ») avec des traces au sol
trop discrètes. Retirés aussi le même jour : bouffée à la détection, grains en tirets (`FlowVelocity`) et rendu « prompt v2 »
(paillettes, étincelles, rayures, filaments penchés vers la tête).
- `ACreaturePawn::UpdateChasePlayerDust` (appelée dans `UpdateChaseCameraImpact`) lance un timer (`Chase Player Dust Interval`,
  0,4 s). Chaque salve (`PlayChasePlayerDustBurst`) crée des `AChaseDustWisp` (`ChaseDustWisp.h/.cpp`, pur affichage, se détruisent seuls) :
  - une depuis un point au hasard autour du joueur, à hauteur du corps (`Start Radius`, `Height`), mouvement : `Speed`, `Travel` ;
  - si `Chase Trail Dust` : une par trace de poussière au sol, avec la chance `Chase Trail Dust Chance`, depuis un point au hasard
    de son segment (`Chase Trail Dust Flight Time / Acceleration / Height`).
  Grains **identiques** pour les deux (taille, quantité) : `Chase Dust Density` / `Chase Dust Size`, communs (retour GP : celles
  du joueur paraissaient bien plus grosses). Lecture seule des traces.
  Hors Chase : timer coupé, traînées en vol en fondu (`Dissipate`).
- Chemin : `BuildChaseDustPath` = départ, puis les cases de `UBoardSubsystem::FindPathAStar(case de départ, case de la tête)`
  (liens et cases bloquées respectés, donc le corps est contourné), à `Height` au-dessus du dessus des cases. Pas de chemin : tout droit.
- `AChaseDustWisp` pilote le Niagara de la trace avec le **même contrat** que `ABlueDustVisual` (`BlueDust/CLAUDE.md` § 7) : un
  segment queue → tête qui **voyage** le long de cette polyligne (dernier point = tête de la Créature, suivie à chaque frame).
  Mouvement `FChaseDustWispMotion` : avancée = distance × t^`Acceleration` (1 = constante pour le joueur, 2,5 = aspiration pour
  les traces), ou vitesse constante `Speed` ; arrêt à `MaxDistance` (0 = la tête). Queue à `Length` derrière, légère ondulation sur le côté des liens
  (`Wobble`, nulle aux deux bouts). Les particules (espace monde) naissent dans la boîte à l'avant et meurent hors du masque
  à l'arrière : la poussière file. Queue avalée : fondu (`Fade Time`). Noms des paramètres User en dur dans `ChaseDustWisp.cpp`.
  Boîte alignée monde : elle colle aux liens (orthogonaux), elle s'élargit seulement un instant dans les virages.
- Niagara `NS_ChasePlayerDust` : copie de `NS_BlueDust` (retouchable sans changer la trace), créée et assignée par
  `Scripts/Python/create_chase_player_dust_niagara.py`. Vide = pas d'effet.
- Pas compté dans `ActiveDetectionEffects`. Réglages : `DA_Entity_Creature` > Creature|Visuals > `Chase Player Dust*`
  (Interval 0,4 s, Speed 220 cm/s, Travel 300 cm, Length 120 cm, Width 60 cm, Start Radius 20 cm, Height 50 cm, Wobble 25 cm,
  Shake 4 cm, Fade Time 0,3 s), `Chase Trail Dust*` (Chance 0,4, Flight Time 1,4 s, Acceleration 2,5, Height 5 cm),
  `Chase Dust Density` 0,8 et `Chase Dust Size` 0,7 (communs).

### Lisibilité des aspirations (13/12/2026)

Demande GP : rendre visibles **d'où partent** les aspirations, **où elles arrivent** et **leur rythme**. Feedback seul.
Code : `UCreatureAspirationFXComponent` (`CreatureAspirationFX.h/.cpp`, composant `AspirationFX` créé dans le constructeur),
appelé par `ACreaturePawn` ; particules restées dans `PlayDetectionParticles`. Réglages : `DA_Entity_Creature` >
Creature|Aspiration > `Aspiration FX` (`FCreatureAspirationFXSettings`). Assets chargés par leur chemin si le champ est vide.
- **Trace qui se décolle** (détection qui trouve quelque chose) : en plus des effets par case, `Trace Peel Effects Per Trace`
  (3) effets resserrés (`Trace Peel Spread` 0,3) le long du segment affiché de chaque trace aspirée
  (`UBlueDustTrailComponent::GetTraceSegment`). Les cases sans trace ni joueur gardent la couleur mais à
  `Bare Cell Strength Scale` (0,3) de la force. Les traces aspirées pâlissent (`SetTraceDim`, `Trace Dim Amount` 0,75)
  pendant l'aspiration, puis reviennent.
- **Rythme en inspirations** : `NS_CreatureDetectionBreath` reçoit `User.PulseInterval` (`Pulse Interval` 0,7 s, même valeur
  que `Aspiration Lean Resist Interval` du joueur) ; débit et attraction montent fort puis retombent à chaque cycle
  (expressions sur Spawn Rate et Point Attraction Force, `Emitter.Age`).
- **Gueule qui avale** : dans les Niagara de détection et de poursuite, les grains blanchissent, brillent et rétrécissent
  en approchant de `User.TargetPosition` (300 cm). Éclat `NS_CreatureMouthFlash` (User `FlashColor`, `FlashScale` ; halo de
  60 cm et 8 grains lents depuis le retour GP du 13/12/2026, avant 140 cm et 14 grains rapides : « cercle de grains trop
  grand ») + lumière ponctuelle optionnelle (`MouthFlashLight`, `Mouth Flash Light Intensity`, **0 = coupée, par défaut**
  depuis le même retour : « de trop » à 2500 lumens) : une fois par inspiration pendant la détection
  (`Mouth Flash Phase` 0,9), un petit (`Chase Flash Scale` 0,35) après chaque bouffée de la poursuite (`Chase Flash Delay` 0,9 s).
- **Courants** : émetteur `Streams` de `NS_CreatureDetectionBreath` (ruban de 16 cm, matériau `M_AspirationStream`
  Intensity 6, couleur × 4 à 8 ; retour GP du 13/12/2026 « ne se voient pas assez » : avant 7 cm, × 3, × 1,5 à 4,5) : particules nées
  au même point, sans bruit, donc sur une même ligne de courant qui spirale vers la gueule. `User.StreamAmount` envoyé par
  le code : 1 seulement sur les cases du joueur ou d'une trace (peu de rubans), 0 ailleurs ; rien sous une force de 0,4.
- **Air** : distorsion **sur la direction aspirée, de la case de départ jusqu'à la cible touchée** (13/12/2026, dernier
  retour GP) : une par case de la ligne, depuis la Créature, jusqu'au joueur (point d'arrêt devant lui) ou jusqu'à la
  trace la plus proche de cette ligne, jamais au-delà (`Haze Max Sources` 4 garde le début), à `Haze Forward` 1 entre la
  gueule (0) et chaque point (1). Une seule direction avec `Single Direction`. Historique du même jour : une seule à 0,35
  entre la gueule et le centre de la zone, puis une devant le joueur / sur chaque trace, puis seulement la case de départ. Ses particules **restent au départ** (attraction
  vers la gueule 20, vitesse max 40 cm/s ; retour GP du même jour : à 160 / 500, elles finissaient autour du ver) et
  s'affaiblissent en dégradé (alpha = réfraction : montée rapide puis (1 − âge)^1,6, vie 1,8 s, sphère 90 cm).
  `NS_CreatureAspirationHaze` (matériau `M_AspirationHaze`, réfraction 2D, `Strength` 0,045 et
  `Scale` 1,5 ; sprites 220–340 cm, 11/s ; renforcée le 13/12/2026, retour GP « peu visible » : avant 0,015, 2, 160–260 cm, 7/s) entre la gueule et la zone
  (`Haze Forward` 0,35), arrêtée à la fin ; traînées au sol (decal `M_AspirationGroundStreak`, `Ground Streak *`,
  orientées vers elle : si elles sont en travers, `Ground Streak Yaw Offset` = 90) ; lumières Movable / Stationary à moins de
  `Light Dim Radius` (450 cm) d'une case de la zone baissées de `Light Dim Amount` (0,6), intensité d'origine remise
  exactement à la fin (et dans `EndPlay`). Une autre feature qui changerait l'intensité d'une de ces lumières pendant ce temps
  serait écrasée.
- **Hiérarchie** : pré-aspiration = fils blancs `NS_CreatureInhaleThreads` (peu, lents, très étirés ; `Inhale Particles`) ;
  poursuite = **version minimale de la détection** (13/12/2026, demande GP) : même Niagara (`Chase Particles`, vide =
  `Detection Particles Found`, donc `NS_CreatureDetectionBreath`), mêmes inspirations (`PulseInterval`), tourbillon et
  gueule qui avale, mais force, zone et échelle `Chase Aspiration *`, `StreamAmount` 0 (aucun courant) ; plus le petit
  scintillement. Avant : bouffées de `NS_CreatureBreath`, qui reste le Niagara par défaut des mini-aspirations (`Mini
  Aspiration Particles`) ; détection = tout le reste.
  **Une seule direction, vers le joueur** (13/12/2026, demande GP) : la salve de poursuite (`SpawnMiniAspiration(…, bChase)`)
  part des `Chase Range` (2) prochaines cases de `ChasePath` (le chemin vers le joueur ; sans chemin : tout droit devant),
  et s'arrête sur le joueur s'il est l'une d'elles : l'effet de sa case part devant lui (`GetPlayerStopLocation`, mêmes
  `Player Stop Distance` / `Player Cell Spread` que la détection). **Bouffées** (à-coups) toutes les `Chase Interval`
  (0,7 s, rythme des à-coups du joueur) : chaque effet n'émet que `Chase Puff Duration` (0,4 s, une seule inspiration :
  `PulseInterval` = cette durée) puis `Deactivate` (timer, lambda liée à la Créature) ; `Chase Effects Per Cell` 1.
  Historique du 13/12/2026 : `Chase Aspiration Interval` 2 s (qui reste celui de la mini-aspiration blanche du tour
  d'alerte), puis 0,4 s avec des salves de 2 s qui se chevauchaient (flux continu, trop de particules : retour GP). Effets **accrochés à
  la Créature** (`SpawnSystemAttached`, KeepWorldPosition, échelle absolue) : ils avancent avec elle ; leur
  `TargetPosition` suit la gueule à chaque image (`UCreatureAspirationFXComponent::FollowMouth`, Tick du composant tant
  qu'un effet suivi vit). Scintillement : un éclat déjà prévu n'est plus repoussé par la salve suivante.
- **Arrêt au joueur** (13/12/2026, demande GP) : si le joueur est dans la zone, sur **sa** ligne (même signe de décalage
  en X et Y depuis la case de départ de la zone), les cases plus loin que lui n'ont aucun effet : ni particules, ni trace
  décollée ou pâlie, ni traînée au sol, ni lumière baissée (zone visuelle `VisualZone` dans `PlayDetectionParticles`).
  Les deux autres lignes ne changent pas. Visuel seul : `Detect` garde sa zone complète. Réglage `Stop At Player`.
  Case du joueur attrapé : l'effet part `Player Stop Distance` (60 cm, max 90 % de la distance) devant lui, côté
  Créature, dans une zone resserrée (`Player Cell Spread` 0,4) : l'aspiration va jusqu'à lui sans le traverser.
  Force de la détection réussie baissée le même jour (`Detection Particles Found Strength` 1,5 → 1, demande GP).
  **Seulement vers ce qu'elle a trouvé** (13/12/2026, demande GP) : seules les lignes (devant, droite, gauche, repérées
  par les signes du décalage depuis Center) qui contiennent le joueur ou une trace aspirée gardent des effets ; les autres
  lignes de la zone n'ont plus rien (`Only Found Directions`). `Bare Cell Strength Scale` ne vaut plus que pour les cases
  vides de ces lignes. **Une seule direction** (même jour, `Single Direction`) : celle du joueur s'il est attrapé, sinon
  celle de la trace la plus récente ; les traces des autres directions ne sont ni décollées, ni pâlies.
- **Détection ratée** (13/12/2026, demande GP) : plus d'aspiration grise, seulement quelques grains blancs (`Miss Color`)
  qui montent lentement du sol des cases à au plus `Miss Range` (2) cases de la Créature : `NS_CreatureDetectionMiss`
  (Minimal, une fois 0,6 s, 8 grains/s soit environ 5 par case, 3–5,5 cm, couleur × 4, boîte 90 × 90 cm au sol, gravité
  inversée 55 + traînée, vie 1,4–2,2 s, matériau `M_BlueDustParticle` ; `Miss Particles`). Retour GP du même jour (« pas
  assez visibles ») : avant 18 grains/s, 1,2–2,5 cm, × 1,5, toute la zone.
  `Miss Ground Particles` décoché = ancienne aspiration grise (`Detection Particles Empty`). Non compté dans `ActiveDetectionEffects`.
- **Poussière autour de la tête** (13/12/2026, demande GP) : `NS_CreatureHeadDust` (copie de `NS_PlayerMarked`, même
  contrat `SparkleRate` / `SparkleColor` / `BodySize`, espace local ; matériau `M_BlueDustParticle`, grains 1,2–2,8 cm,
  vie 1,2–2 s, tourbillon 35, remous 5, attraction 40 vers le centre de la tête (Point Attraction, attracteur = origine de
  la simulation locale, pas de Kill Radius), vitesse max 50). Attaché à la tête, centré sur sa boîte (× `Head Dust Box
  Scale` 0,7), rotation et échelle absolues. Resserré le 13/12/2026 (retour GP : « plus proches, plus centrées ») : avant
  boîte × 1,4, vie 1,6–2,8 s, tourbillon 45, remous 15, vitesse max 120, pas d'attraction. `UpdateHeadDust(Active, Chase)` appelée dans `BeginPlay` et
  `UpdateChaseCameraImpact` : allumée tant qu'elle est active (ou seulement en poursuite : `Head Dust Only In Chase`),
  extinction douce sinon. Réglages `Head Dust *` (Color, Rate 20/s).
- Début : `StartDetectionFX` dans `PlayDetectionParticles` (seulement si elle trouve quelque chose). Fin : `StopDetectionFX`,
  appelée par `UpdateDustShake` dès que le gros tremblement s'arrête (fin des effets, mort, fin du tour du joueur).
- Matériaux générés par `Scripts/Python/create_aspiration_materials.py` (relançable). Niagara créés ou retouchés avec le
  bridge Niagara, sans script.

### Pistes (non faites)

- Supports posés sur les murs proches.
