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

## Aspiration (particules de détection)

À chaque détection, chaque case de la zone envoie des particules vers la Créature (`ACreaturePawn::PlayDetectionParticles`).
Depuis le 11/12/2026 (demande GP), la couleur dépend du **résultat global** : toute la zone en bleu si le joueur ou une trace
est dans la zone, toute la zone en gris sinon (avant : choix case par case).
- Niagara : `Detection Particles Found` / `Detection Particles Empty` (vide = Found pour les deux), dans `DA_Entity_Creature`.
- Couleur envoyée par le code dans le paramètre User `ParticleColor` (Linear Color, nom réglable : `Detection Particles Color Parameter`),
  valeurs `Detection Particles Found Color` (bleu) / `Detection Particles Empty Color` (gris).
- Contrat Niagara : déclarer `User.ParticleColor` et le brancher sur la couleur des particules (Initialize Particle > Color).
  Sinon le Niagara garde sa propre couleur.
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

### Pistes (non faites)

- Supports posés sur les murs proches.
