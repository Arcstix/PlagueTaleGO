// Fill out your copyright notice in the Description page of Project Settings.


#include "BoardGameMode.h"
#include "PlagueTaleGO/Entities/ABoardPawn.h"
#include "PlagueTaleGO/Board/Board.h"
#include "PlagueTaleGO/Board/BoardNode.h"
#include "PlagueTaleGO/Board/BoardSubsystem.h"
#include "PlagueTaleGO/Level/BoardLayout.h"
#include "PlagueTaleGO/Level/BoardPlacementSettings.h"
#include "PlagueTaleGO/Entities/Creature/CreaturePathVisual.h"
#include "PlagueTaleGO/Entities/Creature/CreaturePawn.h"
#include "PlagueTaleGO/Entities/Creature/CreatureSpawnPoint.h"
#include "PlagueTaleGO/Level/Definitions/BoardEntityType.h"
#include "Engine/Engine.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Entities/Player/APlayerPawn.h"
#include "PlagueTaleGO/Turns/GameFlowSubsystem.h"
#include "PlagueTaleGO/Items/BoardItemPickup.h"
#include "PlagueTaleGO/Level/Definitions/BoardItemType.h"
#include "PlagueTaleGO/UI/BoardHUD.h"
#include "PlagueTaleGO/Board/ExitDoor.h"
#include "PlagueTaleGO/Board/ExitNodeSettings.h"

ABoardGameMode::ABoardGameMode()
{
	// Par défaut, le visuel C++ ; un BP enfant peut être choisi dans BP_BoardGameMode
	ItemPickupClass = ABoardItemPickup::StaticClass();
	CreatureSpawnPointClass = ACreatureSpawnPoint::StaticClass();
	CreaturePathVisualClass = ACreaturePathVisual::StaticClass();
	ExitDoorClass = AExitDoor::StaticClass();
	HUDClass = ABoardHUD::StaticClass();
}

void ABoardGameMode::StartPlay()
{
	// Super::StartPlay déclenche le BeginPlay de tous les acteurs du niveau.
	// Avant lui, le moteur a déjà appelé UBoardSubsystem::OnWorldBeginPlay :
	// le graphe est donc construit quand on fait apparaître les pions.
	Super::StartPlay();

	SpawnBoardEntities();

	// 3. Lance la machine à états : StartState → PlayerMoveState…
	UGameFlowSubsystem* GameFlow = GetWorld()->GetSubsystem<UGameFlowSubsystem>();
	if (!GameFlow)
	{
		UE_LOG(LogPlagueTaleGO, Error, TEXT("[GameMode] UGameFlowSubsystem introuvable : partie non lancée."));
		return;
	}

	GameFlow->StartGame(PlayerPawn);
}

void ABoardGameMode::SpawnBoardEntities()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	PlayerPawn = nullptr;
	SpawnPoints.Reset();
	ExitDoors.Reset();

	UBoardSubsystem* BoardSubsystem = World->GetSubsystem<UBoardSubsystem>();
	const ABoard* Board = BoardSubsystem ? BoardSubsystem->GetBoard() : nullptr;
	if (!Board)
	{
		UE_LOG(LogPlagueTaleGO, Error, TEXT("[GameMode] Aucun ABoard : aucun pion créé."));
		return;
	}

	// Les pions et les objets de départ sont décrits par le layout du Board (écrit par le Level Editor)
	for (const FBoardCell& Cell : Board->GetLayout().Cells)
	{
		for (const FBoardEntityPlacement& Placement : Cell.Entities)
		{
			SpawnEntity(Cell, Placement, *BoardSubsystem);
		}

		for (const FBoardItemPlacement& Placement : Cell.Items)
		{
			SpawnItemPickup(Cell, Placement, *BoardSubsystem);
		}
	}

	// Un niveau avec une Créature a des portes sur ses sorties, ouvertes par les spawns neutralisés
	if (SpawnPoints.Num() > 0)
	{
		SpawnExitDoors(*Board, *BoardSubsystem);
	}

	if (!PlayerPawn)
	{
		UE_LOG(LogPlagueTaleGO, Error, TEXT("[GameMode] Aucun départ joueur dans le niveau."));
	}
}

void ABoardGameMode::SpawnEntity(const FBoardCell& Cell, const FBoardEntityPlacement& Placement, UBoardSubsystem& BoardSubsystem)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const UBoardEntityType* Type = Placement.Type;
	if (!Type || !Type->PawnClass)
	{
		UE_LOG(LogPlagueTaleGO, Error, TEXT("[GameMode] Entité sans type (ou type sans PawnClass) sur (%d, %d) : ignorée."),
			Cell.Coord.X, Cell.Coord.Y);
		return;
	}

	ABoardNode* Node = BoardSubsystem.GetNodeAt(Cell.Coord);
	if (!Node)
	{
		UE_LOG(LogPlagueTaleGO, Error, TEXT("[GameMode] Pas d'acteur pour la case (%d, %d) : %s ignorée (niveau non synchronisé)."),
			Cell.Coord.X, Cell.Coord.Y, *GetNameSafe(Type));
		return;
	}

	const FTransform SpawnTransform(
		FRotator(0.f, BoardDirection::ToYaw(Placement.Facing), 0.f),
		Node->GetActorLocation());

	// Création « différée » : l'acteur existe mais son BeginPlay n'est pas encore appelé.
	// On peut ainsi lui transmettre ses réglages AVANT BeginPlay, puis FinishSpawning termine la création.
	// AlwaysSpawn : ne pas annuler l'apparition si le mesh de la case gêne.
	ABoardPawn* Pawn = World->SpawnActorDeferred<ABoardPawn>(
		Type->PawnClass, SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Pawn)
	{
		UE_LOG(LogPlagueTaleGO, Error, TEXT("[GameMode] Impossible de créer %s sur %s (classe abstraite ?)"),
			*GetNameSafe(Type->PawnClass), *GetNameSafe(Node));
		return;
	}

	Pawn->ApplyPlacementSettings(Placement.Settings);
	Pawn->SetEntityType(Placement.Type);
	Pawn->FinishSpawning(SpawnTransform);

	// Place le pion et l'enregistre dans UBoardSubsystem
	Pawn->SnapToNode(Node);

	// Une Créature a un point de spawn visible et un trajet visible
	if (ACreaturePawn* Creature = Cast<ACreaturePawn>(Pawn))
	{
		SpawnCreatureSpawnPoint(*Creature, *Node);
		if (const ABoard* Board = BoardSubsystem.GetBoard())
		{
			SpawnCreaturePathVisual(*Creature, *Board);
		}
	}

	// Le pion joueur est celui dont la classe dérive de APlayerPawn
	if (APlayerPawn* AsPlayer = Cast<APlayerPawn>(Pawn))
	{
		if (PlayerPawn)
		{
			UE_LOG(LogPlagueTaleGO, Error, TEXT("[GameMode] Plusieurs départs joueur : %s ignoré comme joueur."),
				*GetNameSafe(Node));
		}
		else
		{
			PlayerPawn = AsPlayer;
		}
	}

	UE_LOG(LogPlagueTaleGO, Log, TEXT("[GameMode] %s créé sur %s (%d, %d)"),
		*GetNameSafe(Pawn), *GetNameSafe(Node), Cell.Coord.X, Cell.Coord.Y);
}

void ABoardGameMode::SpawnItemPickup(const FBoardCell& Cell, const FBoardItemPlacement& Placement,
	UBoardSubsystem& BoardSubsystem)
{
	UWorld* World = GetWorld();
	if (!World || !ItemPickupClass)
	{
		return;
	}

	UBoardItemType* Type = Placement.Type;
	if (!Type)
	{
		UE_LOG(LogPlagueTaleGO, Error, TEXT("[GameMode] Objet sans type sur (%d, %d) : ignoré."), Cell.Coord.X, Cell.Coord.Y);
		return;
	}

	ABoardNode* Node = BoardSubsystem.GetNodeAt(Cell.Coord);
	if (!Node)
	{
		UE_LOG(LogPlagueTaleGO, Error, TEXT("[GameMode] Pas d'acteur pour la case (%d, %d) : objet %s ignoré (niveau non synchronisé)."),
			Cell.Coord.X, Cell.Coord.Y, *GetNameSafe(Type));
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ABoardItemPickup* Pickup = World->SpawnActor<ABoardItemPickup>(
		ItemPickupClass, Node->GetActorLocation(), FRotator::ZeroRotator, Params);
	if (!Pickup)
	{
		UE_LOG(LogPlagueTaleGO, Error, TEXT("[GameMode] Impossible de créer le visuel de %s sur %s."),
			*GetNameSafe(Type), *GetNameSafe(Node));
		return;
	}

	Pickup->Setup(Type);

	// Le Board devient la référence : c'est lui qui sait qu'un objet est sur cette case
	BoardSubsystem.RegisterItem(Node, Type, Pickup);

	UE_LOG(LogPlagueTaleGO, Log, TEXT("[GameMode] Objet %s posé sur %s (%d, %d)"),
		*GetNameSafe(Type), *GetNameSafe(Node), Cell.Coord.X, Cell.Coord.Y);
}

void ABoardGameMode::SpawnCreatureSpawnPoint(ACreaturePawn& Creature, ABoardNode& Node)
{
	UWorld* World = GetWorld();
	if (!World || !CreatureSpawnPointClass)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ACreatureSpawnPoint* SpawnPoint = World->SpawnActor<ACreatureSpawnPoint>(
		CreatureSpawnPointClass, Node.GetActorLocation(), FRotator::ZeroRotator, Params);
	if (!SpawnPoint)
	{
		UE_LOG(LogPlagueTaleGO, Error, TEXT("[GameMode] Impossible de créer le point de spawn de %s sur %s."),
			*GetNameSafe(&Creature), *GetNameSafe(&Node));
		return;
	}

	SpawnPoint->Setup(&Creature, &Node);
	Creature.SetSpawn(SpawnPoint, &Node);

	SpawnPoints.Add(SpawnPoint);
	SpawnPoint->OnNeutralized.AddDynamic(this, &ABoardGameMode::HandleSpawnPointNeutralized);

	UE_LOG(LogPlagueTaleGO, Log, TEXT("[GameMode] Point de spawn de %s posé sur %s"),
		*GetNameSafe(&Creature), *GetNameSafe(&Node));
}

void ABoardGameMode::SpawnCreaturePathVisual(ACreaturePawn& Creature, const ABoard& Board)
{
	UWorld* World = GetWorld();
	if (!World || !CreaturePathVisualClass)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// À l'origine : les cubes sont placés en coordonnées monde
	ACreaturePathVisual* PathVisual = World->SpawnActor<ACreaturePathVisual>(
		CreaturePathVisualClass, FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (!PathVisual)
	{
		UE_LOG(LogPlagueTaleGO, Error, TEXT("[GameMode] Impossible de créer le trajet visible de %s."), *GetNameSafe(&Creature));
		return;
	}

	PathVisual->Setup(&Creature, &Board);
	Creature.SetPathVisual(PathVisual);
}

void ABoardGameMode::SpawnExitDoors(const ABoard& Board, UBoardSubsystem& BoardSubsystem)
{
	UWorld* World = GetWorld();
	if (!World || !ExitDoorClass)
	{
		return;
	}

	for (const FBoardCell& Cell : Board.GetLayout().Cells)
	{
		ABoardNode* Node = BoardSubsystem.GetNodeAt(Cell.Coord);
		if (!Node || !BoardSubsystem.IsExit(Node))
		{
			continue;
		}

		// Côté de la porte : réglage de la case (Board Editor), Nord par défaut
		const UExitNodeSettings* Settings = Cast<UExitNodeSettings>(Cell.NodeSettings.Get());
		const EBoardDirection Side = Settings ? Settings->DoorSide : EBoardDirection::North;

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AExitDoor* Door = World->SpawnActor<AExitDoor>(ExitDoorClass, Node->GetActorLocation(), FRotator::ZeroRotator, Params);
		if (!Door)
		{
			continue;
		}

		Door->Setup(Node, Side, Board.CellSize);
		ExitDoors.Add(Door);

		UE_LOG(LogPlagueTaleGO, Log, TEXT("[GameMode] Porte posée sur la sortie %s (côté %s)."),
			*GetNameSafe(Node), *UEnum::GetValueAsString(Side));
	}
}

void ABoardGameMode::HandleSpawnPointNeutralized(ACreatureSpawnPoint* SpawnPoint)
{
	for (const ACreatureSpawnPoint* Point : SpawnPoints)
	{
		if (Point && !Point->IsNeutralized())
		{
			return;   // il reste un point de spawn actif : la sortie reste fermée
		}
	}

	UE_LOG(LogPlagueTaleGO, Log, TEXT("[GameMode] Tous les points de spawn sont neutralisés : ouverture des sorties."));
	for (AExitDoor* Door : ExitDoors)
	{
		if (Door)
		{
			Door->Open();
		}
	}
}