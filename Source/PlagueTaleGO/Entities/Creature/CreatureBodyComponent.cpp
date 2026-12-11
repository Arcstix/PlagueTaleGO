#include "CreatureBodyComponent.h"

#include "CreatureBody.h"
#include "CreatureBodyStyle.h"
#include "CreaturePawn.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Board/BoardNode.h"
#include "PlagueTaleGO/Board/BoardSubsystem.h"

UCreatureBodyComponent::UCreatureBodyComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	BodyClass = ACreatureBody::StaticClass();
}

void UCreatureBodyComponent::BeginPlay()
{
	Super::BeginPlay();

	ACreaturePawn* Creature = GetCreature();
	UWorld* World = GetWorld();
	if (!Creature || !World)
	{
		return;
	}
	if (!Style || !BodyClass)
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[CreatureBody] %s : aucun style de corps, le corps n'est pas affiché (les cases restent bloquées)."),
			*Creature->GetName());
		return;
	}

	FActorSpawnParameters Params;
	Params.Owner = Creature;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Body = World->SpawnActor<ACreatureBody>(BodyClass, FTransform::Identity, Params);
	if (!Body)
	{
		UE_LOG(LogPlagueTaleGO, Error, TEXT("[CreatureBody] Impossible de créer le corps de %s."), *Creature->GetName());
		return;
	}
	Body->Setup(Style, Creature);
	PreviousLifeState = Creature->GetLifeState();

	if (UBoardSubsystem* Board = World->GetSubsystem<UBoardSubsystem>())
	{
		Board->OnPawnMoved.AddDynamic(this, &UCreatureBodyComponent::HandlePawnMoved);
	}
	Creature->OnLifeStateChanged.AddDynamic(this, &UCreatureBodyComponent::HandleLifeStateChanged);
}

void UCreatureBodyComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* World = GetWorld())
	{
		if (UBoardSubsystem* Board = World->GetSubsystem<UBoardSubsystem>())
		{
			Board->OnPawnMoved.RemoveDynamic(this, &UCreatureBodyComponent::HandlePawnMoved);
		}
	}
	if (ACreaturePawn* Creature = GetCreature())
	{
		Creature->OnLifeStateChanged.RemoveDynamic(this, &UCreatureBodyComponent::HandleLifeStateChanged);
	}
	if (IsValid(Body))
	{
		Body->Destroy();
	}
	Body = nullptr;

	Super::EndPlay(EndPlayReason);
}

void UCreatureBodyComponent::HandlePawnMoved(ABoardPawn* MovedPawn, ABoardNode* FromNode, ABoardNode* ToNode)
{
	const ACreaturePawn* Creature = GetCreature();
	if (!Body || !Creature || MovedPawn != Creature || !FromNode || !ToNode)
	{
		return;
	}
	Body->AddStep(FromNode->GetActorLocation(), ToNode->GetActorLocation(), FromNode == Creature->GetSpawnNode());
}

void UCreatureBodyComponent::HandleLifeStateChanged(ACreaturePawn* Creature, ECreatureLifeState NewState)
{
	if (Body && Creature)
	{
		if (NewState == ECreatureLifeState::Active)
		{
			Body->ResetBody();
		}
		else if (PreviousLifeState == ECreatureLifeState::Active)
		{
			// La racine d'un ABoardPawn est son mesh : la tête
			Body->Disintegrate(Cast<UStaticMeshComponent>(Creature->GetRootComponent()));
		}
	}
	PreviousLifeState = NewState;
}

ACreaturePawn* UCreatureBodyComponent::GetCreature() const
{
	return Cast<ACreaturePawn>(GetOwner());
}
