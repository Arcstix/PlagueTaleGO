// Fill out your copyright notice in the Description page of Project Settings.


#include "ExitDoor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Board/BoardNode.h"
#include "PlagueTaleGO/Board/BoardSubsystem.h"
#include "PlagueTaleGO/Board/BoardTags.h"
#include "PlagueTaleGO/Entities/Creature/CreaturePawn.h"
#include "PlagueTaleGO/Level/BoardLayout.h"
#include "PlagueTaleGO/Level/Definitions/BoardEntityType.h"
#include "PlagueTaleGO/Level/Definitions/BoardNodeType.h"

AExitDoor::AExitDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;   // tick seulement pendant la descente

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Cube du moteur par défaut : une plaque fine (axe X), large (Y) et haute (Z). Remplaçable dans un BP enfant.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}
	Mesh->SetRelativeScale3D(FVector(0.2f, 1.8f, 2.f));
}

TArray<FExitDoorPlacement> AExitDoor::ComputePlacements(const FBoardLayout& Layout)
{
	TArray<FExitDoorPlacement> Placements;
	for (const FBoardCell& Cell : Layout.Cells)
	{
		if (!Cell.NodeType || !Cell.NodeType->HasBehavior(BoardTags::Node_Exit))
		{
			continue;
		}

		for (uint8 Index = 0; Index < 4; ++Index)
		{
			const EBoardDirection Side = static_cast<EBoardDirection>(Index);
			if (Layout.HasLink(Cell.Coord, Cell.Coord + BoardDirection::ToGridOffset(Side)))
			{
				Placements.Add(FExitDoorPlacement{ Cell.Coord, Side });
			}
		}
	}
	return Placements;
}

bool AExitDoor::LayoutHasCreature(const FBoardLayout& Layout)
{
	for (const FBoardCell& Cell : Layout.Cells)
	{
		for (const FBoardEntityPlacement& Entity : Cell.Entities)
		{
			if (Entity.Type && Entity.Type->PawnClass && Entity.Type->PawnClass->IsChildOf(ACreaturePawn::StaticClass()))
			{
				return true;
			}
		}
	}
	return false;
}

void AExitDoor::Setup(ABoardNode* InExitNode, EBoardDirection Side, float CellSize)
{
	ExitNode = InExitNode;
	if (!ExitNode)
	{
		return;
	}

	// En face de la case : décalée vers le côté choisi, tournée vers lui (axe X du mesh vers Side)
	const FIntPoint Offset = BoardDirection::ToGridOffset(Side);
	const FVector Direction(Offset.X, Offset.Y, 0.f);
	SetActorRotation(FRotator(0.f, BoardDirection::ToYaw(Side), 0.f));

	// Posée sur le sol : le pivot du cube est en son centre, on la monte de la moitié de sa hauteur
	const float HalfHeight = Mesh->Bounds.BoxExtent.Z;
	ClosedLocation = ExitNode->GetActorLocation() + Direction * CellSize * OffsetRatio + FVector(0.f, 0.f, HalfHeight);
	SetActorLocation(ClosedLocation);
	SinkDistance = HalfHeight * 2.f;   // toute sa hauteur : elle disparaît dans le sol

	// La sortie est inaccessible tant que la porte est fermée
	if (UBoardSubsystem* Board = GetWorld()->GetSubsystem<UBoardSubsystem>())
	{
		Board->AddNodeBlocker(ExitNode, this);
	}
}

void AExitDoor::Open()
{
	if (bOpen)
	{
		return;
	}
	bOpen = true;

	// La sortie est jouable dès maintenant, sans attendre la fin de l'animation
	if (UBoardSubsystem* Board = GetWorld()->GetSubsystem<UBoardSubsystem>())
	{
		Board->RemoveNodeBlocker(ExitNode, this);
	}

	UE_LOG(LogPlagueTaleGO, Log, TEXT("[Exit] La porte de %s s'ouvre."), *GetNameSafe(ExitNode));

	OpenElapsed = 0.f;
	SetActorTickEnabled(true);
}

void AExitDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	OpenElapsed += DeltaSeconds;
	const float Progress = FMath::Clamp(OpenElapsed / OpenDuration, 0.f, 1.f);
	const float Alpha = FMath::InterpEaseInOut(0.f, 1.f, Progress, 2.f);
	SetActorLocation(ClosedLocation - FVector(0.f, 0.f, SinkDistance * Alpha));

	if (Progress >= 1.f)
	{
		SetActorHiddenInGame(true);   // entièrement sous le sol
		SetActorTickEnabled(false);
	}
}

