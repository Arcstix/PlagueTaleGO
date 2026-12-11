// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BoardEntityType.h"
#include "PlagueTaleGO/Camera/BoardCameraTypes.h"   // FBoardCameraImpact : struct en UPROPERTY, doit être connue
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
};
