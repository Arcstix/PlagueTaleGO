// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "PlagueTaleGO/Level/BoardPlacementSettings.h"
#include "PlagueTaleGO/Board/BoardTypes.h"
#include "ExitNodeSettings.generated.h"

/**
 * 
 */
UCLASS()
class PLAGUETALEGO_API UExitNodeSettings : public UBoardPlacementSettings
{
	GENERATED_BODY()

public:
	// Côté de la case où se trouve la porte (elle bloque la sortie tant qu'un point de spawn est actif)
	UPROPERTY(EditAnywhere, Category = "Exit|Door", meta = (
		ToolTip = "Side of the cell where the door stands. The door blocks the exit until every creature spawn point is lit."))
	EBoardDirection DoorSide = EBoardDirection::North;
};
