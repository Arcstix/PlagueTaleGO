// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BoardEntityType.h"
#include "PlagueTaleGO/Camera/BoardCameraTypes.h"   // FBoardCameraImpact : struct en UPROPERTY, doit être connue
#include "PlagueTaleGO/Entities/Creature/PlayerAspirationGhost.h"   // FPlayerAspirationGhostSettings (idem)
#include "PlagueTaleGO/Entities/Creature/CreatureAspirationFX.h"     // FCreatureAspirationFXSettings (idem)
#include "CreatureEntityType.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UNiagaraSystem;

/**
 * Type d'entité de la Créature : TOUT son fonctionnement se règle ici (choix du GD).
 * Ce qui dépend du niveau (trajet, points de détection) est dans ses réglages de placement (tâche 3).
 *
 * Le pion lit ces réglages avec ACreaturePawn::GetCreatureType().
 * Les durées sont comptées en tours ennemis.
 */
UCLASS(BlueprintType, meta = (ToolTip = "Creature entity type: every rule of the creature is set here."))
class PLAGUETALEGO_API UCreatureEntityType : public UBoardEntityType
{
	GENERATED_BODY()

	public:
	UCreatureEntityType();

#if WITH_EDITOR
	// Signale une PawnClass qui n'est pas une Créature (Data Validation, et à la sauvegarde)
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

	// --- Déplacement ---

	// Cases parcourues par tour en Patrol, sur le trajet
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Movement", meta = (
		ClampMin = "1", ToolTip = "Cells moved per turn while patrolling along the path."))
	int32 PatrolSpeed = 1;

	// Cases parcourues par tour en Chase, vers sa cible
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Movement", meta = (
		ClampMin = "1", ToolTip = "Cells moved per turn while chasing the player or the blue dust."))
	int32 ChaseSpeed = 1;

	// --- Détection ---

	// Tours d'attente avant de détecter, en Patrol comme en Chase. 0 = juste après le déplacement, dans le même tour.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Detection", meta = (
		ClampMin = "1", ToolTip = "Turns waited before detecting, in patrol and in chase. 0 = right after the move, in the same turn."))
	int32 DetectionDelay = 1;

	// Distance de détection devant, à droite et à gauche de la tête (jamais derrière), sans tenir compte des liens.
	// Une coordonnée sans case compte quand même : un trou ne fait pas gagner de distance (comme le LightArtefact).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Detection", meta = (
		ClampMin = "1",
		ToolTip = "Detection distance in front of, to the right and to the left of the head (never behind). Links are ignored. A grid position without a cell still counts."))
	int32 DetectionRange = 2;

	// Vrai : la détection s'arrête au premier trou de la grille dans chaque direction. Faux : elle le saute et continue.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Detection", meta = (
		ToolTip = "If checked, detection stops at the first grid position without a cell in each direction. Otherwise it skips it and goes on."))
	bool bDetectionStopsAtGap = false;

	// --- Réapparition ---

	// Fin du trajet (et Chase perdu) : la Créature réapparaît-elle au point de spawn ?
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Respawn", meta = (
		ToolTip = "When the creature reaches the end of its path (or loses a chase), does it come back at its spawn point?"))
	bool bRespawnAtPathEnd = true;

	// Tours avant de réapparaître après la fin du trajet. 0 = au tour ennemi suivant.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Respawn", meta = (
		ClampMin = "0", EditCondition = "bRespawnAtPathEnd",
		ToolTip = "Turns before coming back after the end of the path. 0 = on the next enemy turn."))
	int32 PathEndRespawnDelay = 2;

	// LightArtefact sur la tête : la Créature réapparaît-elle ?
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Respawn", meta = (
		ToolTip = "When the LightArtefact hits its head, does the creature come back at its spawn point?"))
	bool bRespawnAfterArtefact = false;

	// Tours avant de réapparaître après le LightArtefact. 0 = au tour ennemi suivant.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Respawn", meta = (
		ClampMin = "0", EditCondition = "bRespawnAfterArtefact",
		ToolTip = "Turns before coming back after being hit by the LightArtefact. 0 = on the next enemy turn."))
	int32 ArtefactRespawnDelay = 2;

	// --- Visuels ---

	// Mesh du point de spawn, affiché sur la case de spawn pendant toute la partie (même quand la Créature est retirée)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Mesh of the spawn point, shown on the spawn cell for the whole game (even while the creature is gone)."))
	TObjectPtr<UStaticMesh> SpawnPointMesh;

	// Échelle du mesh du point de spawn
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Scale of the spawn point mesh."))
	FVector SpawnPointScale = FVector::OneVector;

	// Matériau du point de spawn une fois éclairé par le LightArtefact (vide = pas de changement)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Material of the spawn point once lit by the LightArtefact: the creature will never come back. Empty = no change."))
	TObjectPtr<UMaterialInterface> SpawnPointNeutralizedMaterial;
	
	// Matériau des cubes du trajet (gris transparent)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Material of the path cubes (translucent grey). One cube covers each path cell."))
	TObjectPtr<UMaterialInterface> PathCubeMaterial;

	// Matériau des cubes des points de détection (orange transparent)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Material of the detection point cubes (translucent orange). Replaces the path cube on those cells."))
	TObjectPtr<UMaterialInterface> DetectionCubeMaterial;

	// Matériau des cubes des points de détection à partir de la fin du premier tour de la Créature (rouge lumineux).
	// Vide = ils gardent Detection Cube Material. Le code met PerInstanceCustomData[0] = 1 sur ces cubes.
	// Par défaut : MI_DetectionPointNeon (enfant de MI_LinkNeon).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Material of the detection point cubes once the creature has finished its first turn (glowing red). Empty = they keep Detection Cube Material. PerInstanceCustomData[0] is set to 1."))
	TObjectPtr<UMaterialInterface> DetectionPointActiveMaterial;

	// Matériau posé à la main dans le niveau sur les objets autour des points de détection (ex. les Boolean de L_09).
	// À la fin du premier tour de la Créature, tout objet dont un matériau descend de celui-ci (le matériau lui-même
	// ou une de ses instances) reçoit DetectionPointGlowParameter = 1 : il s'allume en rouge. Vide = rien n'est touché.
	// Par défaut : M_DetectionPointGlow (Scripts/Python/create_detection_point_glow_material.py).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Material applied by hand on the level objects around the detection points (M_DetectionPointGlow). When the creature has finished its first turn, every object using this material or one of its instances gets the Detection Point Glow Parameter set to 1 and lights up. Empty = nothing is changed."))
	TObjectPtr<UMaterialInterface> DetectionPointGlowMaterial;

	// Nom du paramètre scalaire qui allume ce matériau (M_DetectionPointGlow : « DetectionActive », 0 = éteint, 1 = allumé)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Scalar parameter of the Detection Point Glow Material that turns it on (0 = off, 1 = on). M_DetectionPointGlow: DetectionActive."))
	FName DetectionPointGlowParameter = TEXT("DetectionActive");

	// Hauteur des cubes (cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ClampMin = "1", Units = "Centimeters", ToolTip = "Height of the path and detection cubes."))
	float PathCubeHeight = 20.f;

	// Part de la case couverte par un cube (1 = toute la case)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ClampMin = "0.1", ClampMax = "1",
		ToolTip = "Share of the cell covered by a cube. 1 = the whole cell (neighboring cubes touch)."))
	float PathCubeCellFill = 1.f;

	// Matériau du néon dessiné par-dessus les liens du trajet (spawn → fin). Vide = pas de néon.
	// Contrat : lit PerInstanceCustomData[0] (le code y met 1), « Used with Instanced Static Meshes » coché.
	// Par défaut : MI_LinkNeonCreature (enfant de MI_LinkNeon, seule la couleur change).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Neon material drawn over the board links along the path (spawn to end). Empty = no neon. Must read PerInstanceCustomData[0] (set to 1 by code)."))
	TObjectPtr<UMaterialInterface> PathLinkMaterial;

	// Épaisseur du néon par rapport au trait normal. Plus fin que le néon du joueur (1.3) pour que le blanc reste au-dessus.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ClampMin = "1.0", ToolTip = "Thickness of the path neon relative to the normal link. Keep it below the player neon (1.3) so the player highlight stays on top."))
	float PathLinkThicknessScale = 1.15f;

	// Hauteur du néon au-dessus du trait normal (cm), sous le néon du joueur (0.5 cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ClampMin = "0", Units = "Centimeters", ToolTip = "Height of the path neon above the normal link. Keep it below the player neon (0.5 cm)."))
	float PathLinkZOffset = 0.25f;

	// Poursuite (demande GP, 11/12/2026) : les liens de son prochain tour restent rouges (Path Link Material),
	// ceux des tours suivants prennent cette couleur. Mis à jour à la fin de chacun de ses tours
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Chase: color of the links the creature will walk in later turns (the links of its next turn stay red). Applied to a copy of Path Link Material."))
	FLinearColor ChaseLaterLinkColor = FLinearColor(1.f, 0.3f, 0.02f);

	// Paramètre couleur du matériau néon que le code change pour les liens des tours suivants
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Vector parameter of Path Link Material set to Chase Later Link Color for the later-turn links. None = same color as the red links."))
	FName ChaseLaterLinkColorParameter = TEXT("NeonColor");

	// Cubes clignotants sur les cases de la zone pendant le tour d'alerte. Retirés le 13/12/2026 (demande GP) : le signe
	// d'alerte (Detection Alert Marks) suffit. Cocher pour les remettre
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Show blinking cubes on the detection zone cells during the warning turn (off: only the alert sign is shown)."))
	bool bDetectionZoneCubes = false;

	// Matériau des cubes de la zone de détection (rouge transparent)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Material of the detection zone cubes (translucent red), shown during the player's turn before a detection."))
	TObjectPtr<UMaterialInterface> DetectionZoneMaterial;

	// Hauteur des cubes de la zone (cm), un peu plus que les cubes du trajet pour ne pas scintiller avec eux
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ClampMin = "1", Units = "Centimeters",
		ToolTip = "Height of the detection zone cubes. Keep it a bit higher than Path Cube Height so both cubes do not flicker."))
	float DetectionZoneCubeHeight = 30.f;

	// Durée d'un état du clignotement (visible, puis caché)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ClampMin = "0.05", Units = "Seconds",
		ToolTip = "How long the zone cubes stay visible, then hidden, while blinking."))
	float DetectionZoneBlinkInterval = 0.4f;

	// Signe d'alerte (13/12/2026, demande GP) : couronne de petits traits rouges en arc autour de chaque case de la
	// prochaine détection, pendant le tour où la zone est affichée. Un plan à plat par case, dessiné par le matériau
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Alert sign: a ring of small red arc strokes around each cell of the upcoming detection, while the detection zone is shown."))
	bool bDetectionAlertMarks = true;

	// Matériau du signe (plan à plat, UV centrées). Vide = /Game/Materials/M_DetectionAlertMarks, chargé par son chemin
	// (généré par Scripts/Python/create_detection_alert_material.py)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bDetectionAlertMarks",
		ToolTip = "Material of the alert sign (flat plane, centered UVs). Empty = /Game/Materials/M_DetectionAlertMarks."))
	TObjectPtr<UMaterialInterface> DetectionAlertMaterial;

	// Taille du plan du signe, en part de la taille d'une case (1 = une case)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bDetectionAlertMarks",
		ClampMin = "0.1", ClampMax = "2", ToolTip = "Size of the alert sign plane, as a fraction of the cell size (1 = one cell)."))
	float DetectionAlertCellFill = 0.8f;

	// Hauteur du signe au-dessus de la case (cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bDetectionAlertMarks",
		Units = "Centimeters", ToolTip = "Height of the alert sign above the cell."))
	float DetectionAlertZOffset = 2.f;

	// Signe de danger au-dessus de son trou pendant le tour qui précède sa réapparition (13/12/2026, demande GP ;
	// signe provisoire). Toujours face à la caméra (Material Billboard)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Danger sign above the spawn hole during the turn before the creature respawns (always faces the camera)."))
	bool bSpawnWarning = true;

	// Matériau du signe. Vide = /Game/Materials/M_SpawnWarningSign, chargé par son chemin
	// (généré par Scripts/Python/create_spawn_warning_material.py)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bSpawnWarning",
		ToolTip = "Material of the danger sign (billboard UVs). Empty = /Game/Materials/M_SpawnWarningSign."))
	TObjectPtr<UMaterialInterface> SpawnWarningMaterial;

	// Taille du signe dans le monde (cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bSpawnWarning",
		ClampMin = "1", Units = "Centimeters", ToolTip = "Size of the danger sign in the world."))
	float SpawnWarningSize = 70.f;

	// Hauteur du centre du signe au-dessus de la case du trou (cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bSpawnWarning",
		Units = "Centimeters", ToolTip = "Height of the danger sign center above the spawn cell."))
	float SpawnWarningHeight = 150.f;

	// Particules de toutes les cases de la zone quand la détection trouve le joueur ou une trace de poussière bleue.
	// Contrat : paramètre User « TargetPosition » de type Position (voir DetectionParticlesTargetParameter),
	// et paramètre User « ParticleColor » de type Linear Color (voir DetectionParticlesColorParameter).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Niagara system spawned on every zone cell when the detection finds the player or a blue dust trace. Its particles travel to the Target Parameter (type Position) and take the Color Parameter (type Linear Color)."))
	TObjectPtr<UNiagaraSystem> DetectionParticlesFound;

	// Particules de toutes les cases de la zone quand la détection ne trouve rien. Même contrat. Vide = DetectionParticlesFound
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Niagara system spawned on every zone cell when the detection finds nothing. Same contract as above. Empty = Detection Particles Found is used (with the empty color)."))
	TObjectPtr<UNiagaraSystem> DetectionParticlesEmpty;

	// Nom du paramètre User (type Position) qui reçoit la position de la Créature
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Name of the User parameter (type Position, without 'User.') that receives the creature position."))
	FName DetectionParticlesTargetParameter = TEXT("TargetPosition");

	// Hauteur visée au-dessus de la Créature (cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		Units = "Centimeters", ToolTip = "Height above the creature that the particles travel to."))
	float DetectionParticlesTargetHeight = 50.f;

	// Nom du paramètre User (type Linear Color) qui reçoit la couleur de l'aspiration. Le Niagara doit le déclarer et
	// le brancher sur la couleur des particules (Initialize Particle > Color). None = couleur du Niagara inchangée.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Name of the User parameter (type Linear Color, without 'User.') that receives the color of the detection particles. The Niagara systems must declare it and bind it to the particle color. None = the Niagara color is kept."))
	FName DetectionParticlesColorParameter = TEXT("ParticleColor");

	// Couleur de toute l'aspiration quand la détection trouve le joueur ou une trace (bleu de la poussière bleue)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Color of all the detection particles when the detection finds the player or a blue dust trace."))
	FLinearColor DetectionParticlesFoundColor = FLinearColor(0.1f, 0.45f, 1.f, 1.f);

	// Couleur de toute l'aspiration quand la détection ne trouve rien (gris)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Color of all the detection particles when the detection finds nothing."))
	FLinearColor DetectionParticlesEmptyColor = FLinearColor(0.35f, 0.35f, 0.35f, 1.f);

	// Force de l'aspiration (demande GP, 11/12/2026) : un multiplicateur envoyé au Niagara, à brancher sur la quantité
	// de particules (Spawn Rate / Spawn Burst) et, si on veut, leur vitesse. Beaucoup plus fort quand elle trouve
	// le joueur ou une trace, un peu plus faible quand elle ne trouve rien
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Niagara User parameter (Float) receiving the aspiration strength. Multiply the particle count (Spawn Rate / Spawn Burst) and optionally the speed by it. None = not sent."))
	FName DetectionParticlesStrengthParameter = TEXT("AspirationStrength");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ClampMin = "0", ToolTip = "Aspiration strength when the player or a trace is detected (much stronger)."))
	float DetectionParticlesFoundStrength = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ClampMin = "0", ToolTip = "Aspiration strength when nothing is detected (a bit weaker)."))
	float DetectionParticlesEmptyStrength = 0.25f;

	// Arrêt sur image (hit-stop) quand la détection trouve le joueur ou une trace (13/12/2026, demande GP) : le temps
	// du jeu ralentit presque à l'arrêt un court instant, puis tout repart d'un coup. Rien à vide
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Hit-stop when the detection finds the player or a trace: game time almost freezes for a moment, then everything starts at once. Not on an empty detection."))
	bool bDetectionHitStop = true;

	// Durée réelle de l'arrêt (secondes, pas ralenties)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bDetectionHitStop",
		ClampMin = "0.01", ClampMax = "1", Units = "Seconds", ToolTip = "Real duration of the hit-stop."))
	float DetectionHitStopDuration = 0.2f;

	// Vitesse du temps pendant l'arrêt (1 = normale, 0,05 = presque figé)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bDetectionHitStop",
		ClampMin = "0.01", ClampMax = "1", ToolTip = "Game speed during the hit-stop (1 = normal, 0.05 = almost frozen)."))
	float DetectionHitStopTimeDilation = 0.05f;

	// Le joueur penche vers elle par à-coups pendant l'aspiration qui le trouve, lui ou sa trace (13/12/2026, demande GP).
	// Réglages de l'inclinaison : BP_PlayerPawn > Board|Feedback > Aspiration Lean *
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "The player leans toward the creature, with resisting jerks: fully while the detection aspiration that found them (or their trace) lasts, less during the chase and the pre-aspiration turn. Lean settings: BP_PlayerPawn > Board|Feedback > Aspiration Lean."))
	bool bPlayerAspirationLean = true;

	// Force de l'inclinaison pendant toute la poursuite, en dehors de l'aspiration de la détection (13/12/2026, demande GP :
	// « beaucoup moins grande »). Part de l'angle du joueur (1 = comme pendant l'aspiration). 0 = rien
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bPlayerAspirationLean",
		ClampMin = "0", ClampMax = "1",
		ToolTip = "Lean strength during the whole chase, outside the detection aspiration, as a share of the full lean (1 = same as the aspiration). 0 = none."))
	float ChaseLeanStrength = 0.3f;

	// Force de l'inclinaison pendant le tour d'alerte (pré-aspiration blanche, 13/12/2026, demande GP). 0 = rien
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bPlayerAspirationLean",
		ClampMin = "0", ClampMax = "1",
		ToolTip = "Lean strength during the warning turn (white pre-aspiration), as a share of the full lean. 0 = none."))
	float InhaleLeanStrength = 0.2f;

	// Petite aspiration continue pendant toute la poursuite (demande GP, 11/12/2026) : inspirée de l'aspiration à vide
	// (même Niagara ; couleur : Chase Aspiration Color, bleu de la trace depuis le 12/12/2026), mais bien plus faible et sur une zone plus courte, relancée à intervalle
	// régulier autour de la tête. S'arrête uniquement quand elle n'est plus en Chase (mort, destruction)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Small continuous aspiration around the head for the whole chase (like the empty detection aspiration, much weaker and shorter). Stops only when the creature stops chasing."))
	bool bChaseAspiration = true;

	// Distance de la zone (en cases) devant, à droite et à gauche de la tête, comme la détection mais plus courte
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChaseAspiration",
		ClampMin = "1", ToolTip = "Distance in cells (front, right, left of the head, like detection) of the chase aspiration. Keep it below Detection Range."))
	int32 ChaseAspirationRange = 1;

	// Force envoyée au Niagara (AspirationStrength) : bien plus faible que l'aspiration à vide (0,25)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChaseAspiration",
		ClampMin = "0", ToolTip = "Aspiration strength sent to the Niagara during the chase. Much weaker than the empty detection aspiration."))
	float ChaseAspirationStrength = 0.06f;   // 0,08 avant le 12/12/2026 : un peu moins forte (demande GP)

	// Niagara des petites aspirations (poursuite et tour d'alerte), séparé de celui de la vraie détection depuis le
	// 13/12/2026 (demande GP : la détection doit se distinguer des petites aspirations). Même contrat que les Niagara
	// de détection. Vide = /Game/FX/NS_CreatureBreath, chargé par son chemin ; s'il n'existe pas : Detection Particles Empty
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Niagara system of the small aspirations (chase and warning turn), separate from the real detection one. Same contract as the detection Niagara. Empty = /Game/FX/NS_CreatureBreath (then Detection Particles Empty if it does not exist)."))
	TObjectPtr<UNiagaraSystem> MiniAspirationParticles;

	// Nombre d'effets lancés par case à chaque salve : plus de particules sans augmenter la force (demande GP, 12/12/2026).
	// Chaque effet est un Niagara de plus : rester petit
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChaseAspiration",
		ClampMin = "1", ClampMax = "5", ToolTip = "Number of aspiration effects spawned per cell at each burst: more particles without raising the strength. Each one is an extra Niagara, keep it small."))
	int32 ChaseAspirationEffectsPerCell = 2;

	// Aspiration plus condensée vers elle (13/12/2026, demande GP). Chaque effet part d'un point entre la case et la tête :
	// 0 = sur la case (comme la détection), 1 = sur la tête
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChaseAspiration",
		ClampMin = "0", ClampMax = "0.9", ToolTip = "Where each chase aspiration effect starts, between its cell (0) and the creature's head (1). Higher = more condensed around the creature."))
	float ChaseAspirationSpawnPull = 0.4f;

	// Échelle de la zone d'apparition des particules (la forme Shape Location du Niagara suit l'échelle du composant) :
	// 1 = comme la détection, plus petit = particules nées plus serrées
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChaseAspiration",
		ClampMin = "0.05", ClampMax = "1", ToolTip = "Scale of the particle spawn area of each chase aspiration effect (1 = same as the detection). Lower = tighter, more condensed."))
	float ChaseAspirationSpread = 0.35f;

	// Temps entre deux relances (les Niagara d'aspiration finissent seuls : on les relance pour un effet continu)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChaseAspiration",
		ClampMin = "0.1", Units = "Seconds", ToolTip = "Time between two bursts of the chase aspiration (the aspiration Niagara ends by itself, so it is relaunched)."))
	float ChaseAspirationInterval = 2.f;   // le 12/12/2026 (demandes GP) : 1 s, puis 3 s, puis 1,5 s, puis 2 s

	// Couleur des particules de cette aspiration : le bleu de la poussière des traces du joueur (demande GP, 12/12/2026 ;
	// avant : gris de l'aspiration à vide, Detection Particles Empty Color). Envoyée dans Detection Particles Color Parameter
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChaseAspiration",
		ToolTip = "Color of the chase aspiration particles. Blue, like the player's dust trail (before: the grey of the empty detection aspiration)."))
	FLinearColor ChaseAspirationColor = FLinearColor(0.15f, 0.5f, 1.f, 1.f);

	// Mini-aspiration blanche pendant le tour d'alerte, quand la zone de détection clignote (13/12/2026, demande GP).
	// Même effet que la petite aspiration de la poursuite : elle reprend ses réglages (Chase Aspiration Range, Strength,
	// Effects Per Cell, Spawn Pull, Spread, Interval), même si Chase Aspiration est décoché. Seule la couleur change
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Small aspiration around the head during the warning turn (while the detection zone blinks), before the detection. Same effect as the chase aspiration (uses the Chase Aspiration Range / Strength / Effects Per Cell / Spawn Pull / Spread / Interval settings), only the color differs."))
	bool bInhaleAspiration = true;

	// Couleur des particules de cette mini-aspiration : blanc (demande GP)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bInhaleAspiration",
		ToolTip = "Color of the warning-turn aspiration particles (white)."))
	FLinearColor InhaleAspirationColor = FLinearColor(1.f, 1.f, 1.f, 1.f);

	// Poussière bleue qui s'échappe du JOUEUR pendant toute la poursuite et se fait aspirer vers la Créature
	// (demande GP, 12/12/2026). Ce sont les particules de la TRACE (NS_BlueDust, même contrat de paramètres) :
	// chaque salve est une petite traînée (AChaseDustWisp) qui part d'autour du joueur, accélère en courbe
	// et se fait avaler par la tête. S'arrête uniquement quand elle n'est plus en Chase
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "During the whole chase, small streams of the player's blue dust leave the player and are sucked into the creature head. Stops only when the creature stops chasing."))
	bool bChasePlayerDust = true;

	// Niagara de la poussière : celui de la trace ou une copie (contrat de NS_BlueDust, voir BlueDust/CLAUDE.md § 7 :
	// SegmentStart / SegmentEnd, SegmentBoxSize, SegmentMaskSize, TrailAlpha, DustDensity, DustSize, DustShake)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChasePlayerDust",
		ToolTip = "Niagara system of the dust streams: the blue dust trail one (NS_BlueDust) or a copy, same User parameters (SegmentStart/End, SegmentBoxSize, SegmentMaskSize, TrailAlpha, DustDensity, DustSize, DustShake). Empty = no effect."))
	TObjectPtr<UNiagaraSystem> ChasePlayerDustParticles;

	// Temps entre deux traînées
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChasePlayerDust",
		ClampMin = "0.1", Units = "Seconds", ToolTip = "Time between two dust streams."))
	float ChasePlayerDustInterval = 0.4f;

	// Vitesse CONSTANTE des traînées du joueur (cm/s) : la poussière émane de lui et part vers la Créature le long des liens,
	// sans l'accélération de l'aspiration (retour GP du 12/12/2026 : celle-là « trop effet aspiration »)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChasePlayerDust",
		ClampMin = "1", Units = "CentimetersPerSecond", ToolTip = "Constant speed of the player's streams: dust drifts off the player toward the Creature along the links, without the sucked-in acceleration."))
	float ChasePlayerDustSpeed = 220.f;

	// Distance parcourue le long du chemin avant de s'effacer (cm). 0 = jusqu'à la tête de la Créature
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChasePlayerDust",
		ClampMin = "0", Units = "Centimeters", ToolTip = "Distance travelled along the path before fading out. 0 = all the way to the Creature's head."))
	float ChasePlayerDustTravel = 300.f;

	// Longueur de la traînée (cm) : distance entre sa tête et sa queue
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChasePlayerDust",
		ClampMin = "1", Units = "Centimeters", ToolTip = "Length of a dust stream (between its front and its tail)."))
	float ChasePlayerDustLength = 120.f;

	// Largeur de la zone d'apparition autour de la traînée (cm), comme Box Width de la trace
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChasePlayerDust",
		ClampMin = "1", Units = "Centimeters", ToolTip = "Width of the spawn box around the stream (like Box Width of the trail). Wide = sparse field of grains, like the reference."))
	float ChasePlayerDustWidth = 60.f;

	// Les traînées partent d'un point au hasard autour du joueur, dans ce rayon (cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChasePlayerDust",
		ClampMin = "0", Units = "Centimeters", ToolTip = "Streams start from a random point around the player, within this radius."))
	float ChasePlayerDustStartRadius = 20.f;

	// Hauteur de départ au-dessus de l'origine du joueur (cm) : à hauteur du corps, la poussière émane de lui.
	// Le reste du chemin est à cette hauteur au-dessus du dessus des cases
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChasePlayerDust",
		Units = "Centimeters", ToolTip = "Start height above the player origin (body height: the dust drifts off the player). The rest of the path is at this height above the cells."))
	float ChasePlayerDustHeight = 50.f;

	// Ondulation maximale sur le côté des liens (cm, tirée au hasard à chaque traînée), nulle au départ et à l'arrivée.
	// Les traînées suivent le chemin de cases jusqu'à la tête (comme l'aspiration de la détection) : 0 = pile sur les liens
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChasePlayerDust",
		ClampMin = "0", Units = "Centimeters", ToolTip = "Max sideways wobble of the streams around the links they follow (random each stream). Streams follow the cell path to the head. 0 = exactly on the links."))
	float ChasePlayerDustWobble = 25.f;

	// Densité et taille envoyées au Niagara (DustDensity / DustSize, 1 = comme la trace la plus récente), COMMUNES aux
	// traînées du joueur et à celles des traces au sol : visuellement mêmes grains, même quantité (retour GP du 12/12/2026)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChasePlayerDust",
		ClampMin = "0", ClampMax = "1", ToolTip = "DustDensity sent to the Niagara for all chase dust streams (player and ground traces alike). 1 = like the newest trace."))
	float ChaseDustDensity = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChasePlayerDust",
		ClampMin = "0", ToolTip = "DustSize sent to the Niagara for all chase dust streams (player and ground traces alike). 1 = like the newest trace."))
	float ChaseDustSize = 0.7f;

	// Agitation des grains pendant le trajet (DustShake, cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChasePlayerDust",
		ClampMin = "0", Units = "Centimeters", ToolTip = "Jitter of the grains during the flight (DustShake)."))
	float ChasePlayerDustShake = 4.f;

	// Fondu final, une fois la traînée avalée ou la poursuite finie (s)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChasePlayerDust",
		ClampMin = "0.05", Units = "Seconds", ToolTip = "Final fade once the stream is swallowed or the chase ends."))
	float ChasePlayerDustFadeTime = 0.3f;

	// Poussière AU SOL (les traces du joueur) vaguement aspirée pendant la poursuite (demande GP, 12/12/2026) :
	// à chaque salve, chaque trace a une chance de lâcher une traînée qui suit le chemin de cases jusqu'à la tête et y est
	// ASPIRÉE (lente au départ, rapide en arrivant). Visuel seul : les traces ne sont pas modifiées
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChasePlayerDust",
		ToolTip = "The player's blue dust traces on the ground are also sucked in: each trace may release a stream that follows the cell path to the head, speeding up on the way. Visual only, traces are not changed."))
	bool bChaseTrailDust = true;

	// Chance qu'une trace lâche une traînée à chaque salve (0 = jamais, 1 = à chaque salve)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChasePlayerDust && bChaseTrailDust",
		ClampMin = "0", ClampMax = "1", ToolTip = "Chance for each trace to release a stream at each burst (0 = never, 1 = every burst)."))
	float ChaseTrailDustChance = 0.4f;

	// Durée du trajet de la trace jusqu'à la tête
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChasePlayerDust && bChaseTrailDust",
		ClampMin = "0.1", Units = "Seconds", ToolTip = "Flight time of the ground streams to the head."))
	float ChaseTrailDustFlightTime = 1.4f;

	// Force de l'aspiration : exposant de l'avancée (1 = vitesse constante, 2 = accélère, 3 = très lente puis happée)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChasePlayerDust && bChaseTrailDust",
		ClampMin = "1", ClampMax = "5", ToolTip = "How sucked in the ground streams look: 1 = constant speed, 2 = speeds up, 3 = very slow then snatched."))
	float ChaseTrailDustAcceleration = 2.5f;

	// Hauteur au-dessus du dessus des cases (cm) : au ras du sol, comme la trace
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bChasePlayerDust && bChaseTrailDust",
		Units = "Centimeters", ToolTip = "Height of the ground streams above the top of the cells (close to the ground, like the trail)."))
	float ChaseTrailDustHeight = 5.f;


	// GROS tremblement de toute la poussière bleue du joueur pendant l'aspiration (tant qu'un effet de détection est en vie).
	// Garder un net écart avec le tremblement de poursuite pour que les deux se distinguent (0 = aucun)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ClampMin = "0", Units = "Centimeters",
		ToolTip = "BIG shake amplitude of all the player's blue dust traces during the detection effect (while any detection particle system is alive). Keep it clearly above the chase shake. 0 = no shake."))
	float DetectionDustShakeAmplitude = 10.f;

	// MOYEN tremblement de toute la poussière bleue pendant toute la poursuite (Chase), jusqu'à la mort de la Créature (0 = aucun)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ClampMin = "0", Units = "Centimeters",
		ToolTip = "MEDIUM shake amplitude of all the player's blue dust traces for the whole chase, until the chase ends (death of the creature...). 0 = no shake."))
	float ChaseDustShakeAmplitude = 3.f;

	// Durée des transitions entre les niveaux de tremblement (aucun, moyen, gros)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ClampMin = "0", Units = "Seconds",
		ToolTip = "Blend time between shake levels (none, medium chase shake, big detection shake)."))
	float DustShakeBlendTime = 0.3f;

	// Léger tremblement + zoom de la caméra pendant toute la poursuite (arrêtés quand elle n'est plus en Chase)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Camera", meta = (
		ToolTip = "Light camera shake and zoom for the whole chase. They stop when the creature stops chasing (death...)."))
	bool bChaseCameraImpact = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Camera", meta = (EditCondition = "bChaseCameraImpact",
		ToolTip = "Camera shake and zoom kept during the chase: blend in when the chase starts, blend out when it ends. Its Zoom FOV is used during the detection effect."))
	FBoardCameraImpact ChaseCameraImpact;

	// Zoom gardé pendant le reste de la poursuite, une fois l'aspiration finie (plus faible que celui de l'aspiration)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Camera", meta = (EditCondition = "bChaseCameraImpact",
		Units = "Degrees", ToolTip = "Zoom (field of view removed) kept for the rest of the chase once the detection effect is over. Keep it below the Chase Camera Impact zoom."))
	float ChaseCameraZoomAfterDetection = 2.f;

	// Tremblement de la caméra pendant l'aspiration de la détection (quand elle trouve le joueur ou une trace), plus fort
	// que celui du reste de la poursuite (Chase Camera Impact > Shake Amplitude). Demande GP (12/12/2026). Le rig revient
	// en douceur à l'amplitude de la poursuite quand l'aspiration est finie
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Camera", meta = (EditCondition = "bChaseCameraImpact",
		ClampMin = "0", Units = "Centimeters", ToolTip = "Camera shake amplitude during the detection effect (player or trace found). Stronger than the Chase Camera Impact shake, used for the rest of the chase."))
	float ChaseCameraShakeDuringDetection = 9.f;

	// Vignette de poussière (grains fixes bleus et gris, comme la trace du joueur) sur les bords de l'écran
	// pendant toute la poursuite (demande GP, 11/12/2026)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Camera", meta = (
		ToolTip = "Show a dust vignette (tiny still blue and grey grains, like the player's trail) on the screen edges for the whole chase. It fades out when the creature stops chasing (death...)."))
	bool bShowChaseVignette = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Camera", meta = (EditCondition = "bShowChaseVignette",
		ToolTip = "Dust vignette shown during the chase: colors, opacity, grain density and size, where it starts, fade times."))
	FBoardCameraVignette ChaseVignette;

	// --- Souffle de la Créature (12/12/2026, demande GP, référence : A Plague Tale: Resonance). Feedback seul : aucune
	// règle ne change. Inspiration pendant le tour d'alerte, vague au moment de la détection ---

	// Inspiration : pendant le tour où la zone de détection clignote, les bords de l'écran foncent et quelques grains
	// commencent à dériver vers elle. Effacée au début de la détection (la vague prend le relais)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Camera", meta = (
		ToolTip = "Inhale: while the detection zone blinks (the turn before the detection), the screen edges darken and a few grains start drifting toward the creature."))
	bool bDetectionInhaleVignette = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Camera", meta = (EditCondition = "bDetectionInhaleVignette",
		ToolTip = "Vignette shown during the inhale (same settings as the chase vignette; Dark Opacity darkens the edges)."))
	FBoardCameraVignette DetectionInhaleVignette;

	// Vague : au moment de la détection, des grains traversent tout l'écran vers elle pendant quelques secondes
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Camera", meta = (
		ToolTip = "Breath wave: when the detection happens, grains sweep across the whole screen toward the creature for a few seconds."))
	bool bDetectionWave = true;

	// Vague quand elle trouve le joueur ou une trace (couleurs de la poussière du joueur)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Camera", meta = (EditCondition = "bDetectionWave",
		ToolTip = "Breath wave played when the detection finds the player or a trace. When it finds nothing, the same wave is played in Detection Wave Empty Color."))
	FBoardCameraVignetteWave DetectionWave;

	// Aspiration à vide : même vague, grise et plus discrète (même règle de couleur que les particules de détection)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Camera", meta = (EditCondition = "bDetectionWave",
		ToolTip = "Grain color of the wave when the detection finds nothing."))
	FLinearColor DetectionWaveEmptyColor = FLinearColor(0.4f, 0.4f, 0.42f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Camera", meta = (EditCondition = "bDetectionWave",
		ClampMin = "0", ClampMax = "1", ToolTip = "Opacity and darkness multiplier of the wave when the detection finds nothing (1 = same as when it finds something). Low: barely visible on the edges."))
	float DetectionWaveEmptyScale = 0.2f;

	// --- Joueur marqué (12/12/2026, demande GP) : son corps se couvre de points bleus qui scintillent quand le souffle
	// l'attrape, puis un scintillement faible reste pendant toute la poursuite. Feedback seul ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Marked player: blue sparkles on the player's body when the detection catches the player, then a faint sparkle for the rest of the chase."))
	bool bPlayerMark = true;

	// Niagara attaché au joueur. Vide = /Game/FX/NS_PlayerMarked. Contrat : paramètres User SparkleRate (Float,
	// particules par seconde), SparkleColor (Linear Color), BodySize (Vector : largeur, profondeur, hauteur du corps, cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bPlayerMark",
		ToolTip = "Niagara attached to the player. Empty = /Game/FX/NS_PlayerMarked. User parameters: SparkleRate (Float, particles per second), SparkleColor (Linear Color), BodySize (Vector: body width, depth, height in cm)."))
	TObjectPtr<UNiagaraSystem> PlayerMarkParticles;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bPlayerMark",
		ToolTip = "Color of the sparkles (values above 1 glow)."))
	FLinearColor PlayerMarkColor = FLinearColor(0.3f, 1.2f, 4.f, 1.f);

	// Particules par seconde juste après la détection du joueur, pendant Player Mark Burst Time
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bPlayerMark",
		ClampMin = "0", ToolTip = "Sparkles per second right after the player is detected, for Player Mark Burst Time."))
	float PlayerMarkDetectionRate = 120.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bPlayerMark",
		ClampMin = "0", Units = "Seconds", ToolTip = "How long the strong sparkle lasts after the player is detected."))
	float PlayerMarkBurstTime = 3.f;

	// Particules par seconde pendant le reste de la poursuite (0 = rien après la bouffée). Aussi quand la poursuite
	// commence sur une trace : le joueur est traqué
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bPlayerMark",
		ClampMin = "0", ToolTip = "Sparkles per second for the rest of the chase (0 = none after the burst). Also used when the chase starts on a trace."))
	float PlayerMarkChaseRate = 12.f;

	// --- Double du joueur aspiré (13/12/2026, demande GP) : quand la détection trouve le joueur ou une trace, une copie translucide
	// de son personnage, légèrement décalée, tremble fort et se fait aspirer vers la Créature. Feedback seul ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Aspirated double: when the detection finds the player or a trace, a faint translucent copy of the character, slightly offset, shakes hard and is pulled toward the creature."))
	bool bPlayerGhost = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (EditCondition = "bPlayerGhost",
		ToolTip = "Look and motion of the aspirated double."))
	FPlayerAspirationGhostSettings PlayerGhost;

	// Lisibilité des aspirations (13/12/2026, demande GP) : rythme en inspirations, trace qui se décolle et pâlit,
	// gueule qui avale, air qui se trouble, traînées au sol, lumières qui faiblissent, fils blancs de la pré-aspiration.
	// Appliqué par UCreatureAspirationFXComponent (et ACreaturePawn pour les particules). Feedback seul
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Aspiration", meta = (
		ToolTip = "Readability of the aspirations: inhale pulses, peeling and fading trace, swallowing mouth (flash + light), heat haze, ground streaks, dimming lights, white threads of the pre-aspiration. Feedback only."))
	FCreatureAspirationFXSettings AspirationFX;

	// Apparition (demande GP, 11/12/2026) : gros tremblement + petit zoom de la caméra tourné vers elle,
	// à chaque fois qu'elle sort de son trou (Spawn)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Camera", meta = (
		ToolTip = "Play a camera pulse (big shake + small zoom toward the creature) each time it appears."))
	bool bSpawnCameraPulse = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Camera", meta = (
		EditCondition = "bSpawnCameraPulse",
		ToolTip = "Camera pulse played when the creature appears: big shake, small zoom, slight turn toward it."))
	FBoardCameraPulse SpawnCameraPulse;
};
