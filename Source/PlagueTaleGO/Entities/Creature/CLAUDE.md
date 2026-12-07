# Entities/Creature — La Créature (le Ver)

> Lire d'abord `/CLAUDE.md` et `/Source/PlagueTaleGO/CLAUDE.md`.
> Pour l'instant, ce fichier ne couvre que le **corps visible** (07/12/2026). Le reste de la Créature (trajet, détection, poursuite, réapparition) est à documenter ici par sa feature.

## Corps visible

Le corps a deux faces séparées :
- **La règle** (`ACreaturePawn`, inchangé) : chaque case quittée est bloquée (`AddNodeBlocker`), puis libérée par `ClearBody()` au retrait. L'ancien visuel (ISM `BodySegments`, un mesh par case) se désactive en laissant `Body Segment Mesh` vide dans `DA_Entity_Creature`.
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
3. `DA_Entity_Creature` : laisser `Body Segment Mesh` vide (ancien visuel).
4. Régler `Axis Height` à la hauteur de la tête, puis le reste à l'œil en PIE (`Seed` fixe pour comparer deux réglages).

### Recettes

- **Nouvel aspect de corps** : nouveau Data Asset `DA_CreatureBody_<Nom>`, assigné au composant.
- **Nouveau comportement visuel** (ex. supports posés sur les murs proches) : sous-classe de `ACreatureBody` (rendre `virtual` les fonctions nécessaires), choisie dans `Body Class` du composant. Ne pas toucher à `ACreaturePawn`.

### Décisions

- 07/12/2026 : spline + ISM, plutôt que PCG (trop lourd pour une construction progressive en jeu) ou `USplineMeshComponent` (déforme un mesh continu, pas des piques séparés).
- Le corps part du trou du spawn. Cette case reste bloquée par le point de spawn, pas par le corps.
- Les piques peuvent déborder des cases (réglage à l'œil, choix GD).
- Ombre : les Virtual Shadow Maps gardent en cache l'ombre des objets immobiles, et un changement de matériau ne l'invalide pas. Pendant la désagrégation seulement, les piques et la tête passent en `Shadow Cache Invalidation Behavior = Always` pour que l'ombre suive le dissolve, puis reviennent en `Auto`.
- Dissolve : la valeur du bruit doit rester entre 0 et 1 (Noise : Levels 1, Turbulence décoché, Output 0–1, puis Saturate). Sinon, une partie du mesh reste entière et disparaît d'un coup à la fin.

### Pistes (non faites)

- Supports posés sur les murs proches.
- Supprimer l'ancien visuel `BodySegments` de `ACreaturePawn` (fichier partagé : à coordonner avec l'équipe).
