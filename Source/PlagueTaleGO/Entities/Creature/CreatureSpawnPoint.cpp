// Fill out your copyright notice in the Description page of Project Settings.


#include "CreatureSpawnPoint.h"
#include "CreaturePawn.h"
#include "Components/StaticMeshComponent.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Level/Definitions/CreatureEntityType.h"
#include "Engine/World.h"
#include "PlagueTaleGO/Board/BoardSubsystem.h"

ACreatureSpawnPoint::ACreatureSpawnPoint()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;

	// Ne doit pas intercepter le clic destiné à la case en dessous
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ACreatureSpawnPoint::Setup(ACreaturePawn* InCreature, ABoardNode* InNode)
{
	Creature = InCreature;
	Node = InNode;
	
	// La case du point de spawn est inaccessible tant qu'il existe (joueur et pathfinding)
	if (UBoardSubsystem* Board = GetWorld() ? GetWorld()->GetSubsystem<UBoardSubsystem>() : nullptr)
	{
		Board->AddNodeBlocker(Node, this);
		// Le LightArtefact doit pouvoir l'éclairer : il n'occupe pas sa case, il s'enregistre
		Board->RegisterLightReceiver(Node, this);
	}

	const UCreatureEntityType* Type = Creature ? Creature->GetCreatureType() : nullptr;
	if (!Type || !Mesh)
	{
		return;
	}

	if (!Type->SpawnPointMesh)
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[Creature] %s : aucun Spawn Point Mesh dans %s, le point de spawn est invisible."),
			*GetNameSafe(Creature), *GetNameSafe(Type));
	}

	Mesh->SetStaticMesh(Type->SpawnPointMesh);
	Mesh->SetRelativeScale3D(Type->SpawnPointScale);

	// Surélève légèrement le visuel au-dessus de la case
	AddActorWorldOffset(FVector(0.f, 0.f, HeightOffset));
}

void ACreatureSpawnPoint::OnLitByArtefact(UBoardItem* Item, ABoardNode* InNode)
{
	if (bNeutralized)
	{
		return;
	}
	bNeutralized = true;

	// Nouveau visuel : le joueur voit que la Créature ne reviendra plus
	const UCreatureEntityType* Type = Creature ? Creature->GetCreatureType() : nullptr;
	if (Type && Type->SpawnPointNeutralizedMaterial && Mesh)
	{
		Mesh->SetMaterial(0, Type->SpawnPointNeutralizedMaterial);
	}

	// La case redevient praticable : on retire le bloqueur posé dans Setup (le joueur peut marcher sur le trou)
	if (UBoardSubsystem* Board = GetWorld() ? GetWorld()->GetSubsystem<UBoardSubsystem>() : nullptr)
	{
		Board->RemoveNodeBlocker(Node, this);
	}

	// Le spawn disparaît de la scène. Caché plutôt que détruit : la Créature (SpawnPoint) et le plateau
	// (récepteurs de lumière) gardent un pointeur vers lui ; un acteur détruit laisserait ces références mortes.
	// bNeutralized empêche tout nouvel effet s'il est éclairé à nouveau.
	SetActorHiddenInGame(true);

	if (Creature)
	{
		Creature->NeutralizeSpawn();
	}
	OnNeutralized.Broadcast(this);
}

