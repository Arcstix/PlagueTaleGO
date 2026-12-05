// Fill out your copyright notice in the Description page of Project Settings.


#include "CreaturePathVisual.h"
#include "CreaturePawn.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Board/Board.h"
#include "PlagueTaleGO/Level/Definitions/CreatureEntityType.h"
#include "TimerManager.h"
#include "PlagueTaleGO/Board/BoardNode.h"

namespace
{
	// Le cube de base du moteur mesure 100 cm de côté, pivot au centre
	constexpr float EngineCubeSize = 100.f;
}

ACreaturePathVisual::ACreaturePathVisual()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	PathCubes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("PathCubes"));
	PathCubes->SetupAttachment(RootComponent);

	DetectionCubes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("DetectionCubes"));
	DetectionCubes->SetupAttachment(RootComponent);

	ZoneCubes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ZoneCubes"));
	ZoneCubes->SetupAttachment(RootComponent);

	// Cube du moteur par défaut (remplaçable dans un BP enfant, sur chaque composant)
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	for (UInstancedStaticMeshComponent* Cubes : { PathCubes.Get(), DetectionCubes.Get(), ZoneCubes.Get() })
	{
		if (CubeMesh.Succeeded())
		{
			Cubes->SetStaticMesh(CubeMesh.Object);
		}
		// Ne doit jamais intercepter le clic destiné aux cases, ni projeter d'ombre sur le plateau
		Cubes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Cubes->SetCastShadow(false);
	}
}

void ACreaturePathVisual::Setup(const ACreaturePawn* InCreature, const ABoard* InBoard)
{
	const UCreatureEntityType* Type = InCreature ? InCreature->GetCreatureType() : nullptr;
	if (!Type || !InBoard)
	{
		return;
	}

	if (!Type->PathCubeMaterial || !Type->DetectionCubeMaterial)
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[Creature] %s : Path Cube Material ou Detection Cube Material vide dans %s."),
			*GetNameSafe(InCreature), *GetNameSafe(Type));
	}
	PathCubes->SetMaterial(0, Type->PathCubeMaterial);
	DetectionCubes->SetMaterial(0, Type->DetectionCubeMaterial);
	ZoneCubes->SetMaterial(0, Type->DetectionZoneMaterial);

	// Réglages de la zone, gardés pour ShowDetectionZone.
	// Un peu moins large que la case : aucune face ne coïncide avec celles des cubes du trajet.
	Board = InBoard;
	ZoneCubeWidth = Board.IsValid() ? Board->CellSize * FMath::Min(Type->PathCubeCellFill, 0.98f) : 0.f;
	ZoneCubeHeight = Type->DetectionZoneCubeHeight;
	ZoneBlinkInterval = Type->DetectionZoneBlinkInterval;

	// Taille d'un cube : toute la case (CellFill), sur la hauteur réglée
	const float Width = InBoard->CellSize * Type->PathCubeCellFill;
	const FVector Scale(Width / EngineCubeSize, Width / EngineCubeSize, Type->PathCubeHeight / EngineCubeSize);

	for (const FIntPoint& Coord : InCreature->GetPath())
	{
		// Le pivot du cube est en son centre : on le monte de la moitié de sa hauteur pour qu'il pose sur la case
		const FVector Location = InBoard->GridToWorld(Coord) + FVector(0.f, 0.f, Type->PathCubeHeight * 0.5f);
		const FTransform Transform(FRotator::ZeroRotator, Location, Scale);

		// Un point de détection remplace le cube gris (une seule couleur par case)
		UInstancedStaticMeshComponent* Cubes = InCreature->IsDetectionPoint(Coord) ? DetectionCubes : PathCubes;
		Cubes->AddInstance(Transform, /*bWorldSpace*/ true);
	}
}

void ACreaturePathVisual::SetPathVisible(bool bVisible)
{
	PathCubes->SetVisibility(bVisible);
	DetectionCubes->SetVisibility(bVisible);
}

void ACreaturePathVisual::ShowDetectionZone(const TArray<ABoardNode*>& Nodes)
{
	HideDetectionZone();
	if (!Board.IsValid() || Nodes.IsEmpty())
	{
		return;
	}

	const FVector Scale(ZoneCubeWidth / EngineCubeSize, ZoneCubeWidth / EngineCubeSize, ZoneCubeHeight / EngineCubeSize);
	for (const ABoardNode* Node : Nodes)
	{
		if (!Node)
		{
			continue;
		}
		const FVector Location = Board->GridToWorld(Node->GetGridCoord()) + FVector(0.f, 0.f, ZoneCubeHeight * 0.5f);
		ZoneCubes->AddInstance(FTransform(FRotator::ZeroRotator, Location, Scale), /*bWorldSpace*/ true);
	}

	// Clignote jusqu'à HideDetectionZone (début de la détection)
	ZoneCubes->SetVisibility(true);
	GetWorldTimerManager().SetTimer(ZoneBlinkTimer, this, &ACreaturePathVisual::ToggleZoneBlink, ZoneBlinkInterval, /*bLoop*/ true);
}

void ACreaturePathVisual::HideDetectionZone()
{
	GetWorldTimerManager().ClearTimer(ZoneBlinkTimer);
	ZoneCubes->ClearInstances();
	ZoneCubes->SetVisibility(false);
}

bool ACreaturePathVisual::IsDetectionZoneShown() const
{
	return ZoneCubes && ZoneCubes->GetInstanceCount() > 0;
}

void ACreaturePathVisual::ToggleZoneBlink()
{
	ZoneCubes->ToggleVisibility();
}
