#include "BoardHUD.h"
#include "BoardLevelEndWidget.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Progression/BoardLevelFlowSubsystem.h"
#include "PlagueTaleGO/Turns/GameFlowSubsystem.h"
#include "PlagueTaleGO/Turns/States/VictoryState.h"
#include "Engine/World.h"
#include "TimerManager.h"

void ABoardHUD::BeginPlay()
{
	Super::BeginPlay();

	if (const UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this))
	{
		LevelFlow->FadeIn(GetOwningPlayerController());
	}

	UWorld* World = GetWorld();
	if (UGameFlowSubsystem* GameFlow = World ? World->GetSubsystem<UGameFlowSubsystem>() : nullptr)
	{
		GameFlow->OnStateChanged.AddDynamic(this, &ABoardHUD::HandleGameFlowStateChanged);
	}

	if (!LevelEndWidgetClass)
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[HUD] %s : Level End Widget Class vide, aucun écran de fin ne sera affiché."), *GetNameSafe(GetClass()));
	}
}

void ABoardHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UWorld* World = GetWorld();
	if (UGameFlowSubsystem* GameFlow = World ? World->GetSubsystem<UGameFlowSubsystem>() : nullptr)
	{
		GameFlow->OnStateChanged.RemoveDynamic(this, &ABoardHUD::HandleGameFlowStateChanged);
	}
	if (World)
	{
		World->GetTimerManager().ClearTimer(LevelEndTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void ABoardHUD::HandleGameFlowStateChanged(UGameFlowState* NewState)
{
	UWorld* World = GetWorld();
	if (!World || !NewState || !NewState->IsA<UVictoryState>())
	{
		return;
	}

	if (LevelEndDelay <= 0.f)
	{
		ShowLevelEnd();
		return;
	}
	World->GetTimerManager().SetTimer(LevelEndTimer, this, &ABoardHUD::ShowLevelEnd, LevelEndDelay, false);
}

void ABoardHUD::ShowLevelEnd()
{
	if (LevelEndWidget || !LevelEndWidgetClass)
	{
		return;
	}
	LevelEndWidget = CreateWidget<UBoardLevelEndWidget>(GetOwningPlayerController(), LevelEndWidgetClass);
	if (LevelEndWidget)
	{
		LevelEndWidget->AddToViewport();
	}
}
