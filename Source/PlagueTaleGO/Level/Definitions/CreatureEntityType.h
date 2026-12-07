// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BoardEntityType.h"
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

	// Hauteur des cubes (cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ClampMin = "1", Units = "Centimeters", ToolTip = "Height of the path and detection cubes."))
	float PathCubeHeight = 20.f;

	// Part de la case couverte par un cube (1 = toute la case)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ClampMin = "0.1", ClampMax = "1",
		ToolTip = "Share of the cell covered by a cube. 1 = the whole cell (neighboring cubes touch)."))
	float PathCubeCellFill = 1.f;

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

	// Mesh d'un segment de corps, posé sur chaque case quittée par la Créature (orienté dans le sens de la marche)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Mesh of a body segment, placed on every cell the creature leaves. Its X axis points in the direction of the move."))
	TObjectPtr<UStaticMesh> BodySegmentMesh;

	// Matériau du segment (vide = celui du mesh)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Material of the body segments. Empty = the mesh's own material."))
	TObjectPtr<UMaterialInterface> BodySegmentMaterial;

	// Échelle du segment
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Scale of the body segments."))
	FVector BodySegmentScale = FVector::OneVector;

	// Hauteur du segment au-dessus du centre de la case (cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		Units = "Centimeters", ToolTip = "Height of the body segments above the cell center."))
	float BodySegmentHeightOffset = 0.f;

	// Particules d'une case de la zone où se trouve le joueur ou une trace de poussière bleue (même aspect que la poussière bleue).
	// Contrat : paramètre User « TargetPosition » de type Position (voir DetectionParticlesTargetParameter).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Niagara system spawned on a zone cell holding the player or a blue dust trace (same look as the blue dust). Its particles travel to the User parameter below (type Position)."))
	TObjectPtr<UNiagaraSystem> DetectionParticlesFound;

	// Particules d'une case vide de la zone (grises). Même contrat.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Niagara system spawned on an empty zone cell (grey particles). Same contract as above."))
	TObjectPtr<UNiagaraSystem> DetectionParticlesEmpty;

	// Nom du paramètre User (type Position) qui reçoit la position de la Créature
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		ToolTip = "Name of the User parameter (type Position, without 'User.') that receives the creature position."))
	FName DetectionParticlesTargetParameter = TEXT("TargetPosition");

	// Hauteur visée au-dessus de la Créature (cm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature|Visuals", meta = (
		Units = "Centimeters", ToolTip = "Height above the creature that the particles travel to."))
	float DetectionParticlesTargetHeight = 50.f;
};
