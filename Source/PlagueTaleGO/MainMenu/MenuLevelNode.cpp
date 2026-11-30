#include "MenuLevelNode.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"

namespace MenuLevelNodeTags
{
	const FName Locked(TEXT("MenuLocked"));
	const FName Unlocked(TEXT("MenuUnlocked"));
	const FName Completed(TEXT("MenuCompleted"));
	const FName Selected(TEXT("MenuSelected"));
	const FName Hovered(TEXT("MenuHovered"));
}

AMenuLevelNode::AMenuLevelNode()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	ClickVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("ClickVolume"));
	ClickVolume->SetupAttachment(Root);
	ClickVolume->SetBoxExtent(FVector(300.f, 300.f, 100.f));
	// Requêtes seulement, ne bloque rien : le clic est testé par TraceClickVolume, composant par composant
	ClickVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	ClickVolume->SetCollisionResponseToAllChannels(ECR_Ignore);

	FocusCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FocusCamera"));
	FocusCamera->SetupAttachment(Root);
	FocusCamera->SetRelativeLocationAndRotation(FVector(-600.f, 0.f, 600.f), FRotator(-40.f, 0.f, 0.f));
}

void AMenuLevelNode::BeginPlay()
{
	Super::BeginPlay();
	ApplyTaggedVisibility();
}

void AMenuLevelNode::InitLevel(int32 InLevelIndex, EMenuLevelState InLevelState)
{
	LevelIndex = InLevelIndex;
	LevelState = InLevelState;
	ApplyTaggedVisibility();
	OnLevelStateChanged(LevelState);
}

void AMenuLevelNode::SetSelected(bool bInSelected)
{
	if (bSelected == bInSelected)
	{
		return;
	}
	bSelected = bInSelected;
	ApplyTaggedVisibility();
	OnSelectionChanged(bSelected);
}

void AMenuLevelNode::SetHovered(bool bInHovered)
{
	if (bHovered == bInHovered)
	{
		return;
	}
	bHovered = bInHovered;
	ApplyTaggedVisibility();
	OnHoverChanged(bHovered);
}

bool AMenuLevelNode::TraceClickVolume(const FVector& Start, const FVector& End, float& OutDistance) const
{
	FHitResult Hit;
	if (!ClickVolume->LineTraceComponent(Hit, Start, End, FCollisionQueryParams(SCENE_QUERY_STAT(MenuLevelNodeClick), false)))
	{
		return false;
	}
	OutDistance = Hit.Distance;
	return true;
}

void AMenuLevelNode::ApplyTaggedVisibility()
{
	const FName StateTag = LevelState == EMenuLevelState::Locked ? MenuLevelNodeTags::Locked
		: LevelState == EMenuLevelState::Completed ? MenuLevelNodeTags::Completed
		: MenuLevelNodeTags::Unlocked;

	TArray<USceneComponent*> Components;
	GetComponents(Components);
	for (USceneComponent* Component : Components)
	{
		if (Component->ComponentTags.IsEmpty())
		{
			continue;
		}

		const bool bHasStateTag = Component->ComponentHasTag(MenuLevelNodeTags::Locked)
			|| Component->ComponentHasTag(MenuLevelNodeTags::Unlocked)
			|| Component->ComponentHasTag(MenuLevelNodeTags::Completed);
		const bool bHasSelectedTag = Component->ComponentHasTag(MenuLevelNodeTags::Selected);
		const bool bHasHoveredTag = Component->ComponentHasTag(MenuLevelNodeTags::Hovered);
		if (!bHasStateTag && !bHasSelectedTag && !bHasHoveredTag)
		{
			continue;
		}

		// Plusieurs tags se combinent : visible seulement si toutes les conditions sont remplies
		const bool bVisible = (!bHasStateTag || Component->ComponentHasTag(StateTag))
			&& (!bHasSelectedTag || bSelected)
			&& (!bHasHoveredTag || bHovered);
		Component->SetVisibility(bVisible);
	}
}
