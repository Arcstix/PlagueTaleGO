// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PlagueTaleGO/Board/BoardTypes.h"
#include "ExitDoor.generated.h"

class UStaticMeshComponent;
class ABoardNode;
struct FBoardLayout;

struct FExitDoorPlacement
{
	FIntPoint ExitCoord = FIntPoint::ZeroValue;
	EBoardDirection Side = EBoardDirection::North;
};

/**
 * Porte d'une case de sortie, créée par le GameMode dans les niveaux avec une Créature.
 * Une porte par lien de la sortie, posée sur le bord de ce lien : chacune bloque la sortie avec un bloqueur de case.
 * Open() retire le bloqueur et l'enfonce dans le sol. Pas de collision : le clic atteint les cases.
 * Le mesh, la taille et l'animation se règlent dans un BP enfant.
 */
UCLASS()
class PLAGUETALEGO_API AExitDoor : public AActor
{
	GENERATED_BODY()

public:
	AExitDoor();

	virtual void Tick(float DeltaSeconds) override;

	// Règle de placement, en données pures : partagée par le GameMode et l'aperçu du Board Editor
	static TArray<FExitDoorPlacement> ComputePlacements(const FBoardLayout& Layout);

	// Seuls les niveaux avec une Créature ont des portes
	static bool LayoutHasCreature(const FBoardLayout& Layout);

	// Place la porte sur le bord Side de la case de sortie et bloque la case
	void Setup(ABoardNode* InExitNode, EBoardDirection Side, float CellSize);

	// Débloque la sortie et enfonce la porte dans le sol
	void Open();

	UFUNCTION(BlueprintPure, Category = "Exit")
	bool IsOpen() const { return bOpen; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "Exit")
	TObjectPtr<UStaticMeshComponent> Mesh;

	// Distance de la porte au centre de la case, en part de la taille d'une case (0.5 = sur le bord)
	UPROPERTY(EditDefaultsOnly, Category = "Exit", meta = (ClampMin = "0", ClampMax = "1",
		ToolTip = "Distance from the cell center to the door, as a share of the cell size. 0.5 = on the cell edge."))
	float OffsetRatio = 0.5f;

	// Durée de la descente
	UPROPERTY(EditDefaultsOnly, Category = "Exit", meta = (ClampMin = "0.05", Units = "Seconds",
		ToolTip = "How long the door takes to sink into the ground."))
	float OpenDuration = 1.f;

	UPROPERTY(VisibleInstanceOnly, Category = "Exit")
	TObjectPtr<ABoardNode> ExitNode;

private:
	bool bOpen = false;
	float OpenElapsed = 0.f;
	FVector ClosedLocation = FVector::ZeroVector;
	float SinkDistance = 0.f;
};
