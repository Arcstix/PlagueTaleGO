// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "PlagueTaleGO/Level/BoardPlacementSettings.h"
#include "CreaturePlacementSettings.generated.h"

/**
 * Réglages du placement d'une Créature dans un niveau (Board Editor > case de la Créature > Selected Cell > entité).
 * Activé en choisissant cette classe dans DA_Entity_Creature > Settings Class.
 * Reçu par ACreaturePawn::ApplyPlacementSettings, avant BeginPlay.
 *
 * La case où l'entité est posée est le point de spawn : elle ne fait pas partie du trajet.
 * Coordonnées de grille : +X = Nord, +Y = Est (voir EBoardDirection).
 */
UCLASS(meta = (DisplayName = "Creature Placement Settings"))
class PLAGUETALEGO_API UCreaturePlacementSettings : public UBoardPlacementSettings
{
	GENERATED_BODY()

public:
	// Vrai si Coord est un point de détection
	bool IsDetectionPoint(FIntPoint Coord) const { return DetectionPoints.Contains(Coord); }

	// Trajet dans l'ordre, en partant de la case voisine du spawn. La dernière case est la fin du trajet.
	UPROPERTY(EditAnywhere, Category = "Creature|Path", meta = (
		ToolTip = "Path cells in order, starting with the cell next to the spawn point (the spawn cell is not part of the path). The creature leaves the game after the last one."))
	TArray<FIntPoint> Path;

	// Cases du trajet où la Créature s'arrête pour détecter
	UPROPERTY(EditAnywhere, Category = "Creature|Path", meta = (
		ToolTip = "Path cells where the creature stops to detect. Each one must be in Path."))
	TArray<FIntPoint> DetectionPoints;
};
