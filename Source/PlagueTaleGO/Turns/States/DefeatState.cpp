#include "DefeatState.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Audio/AudioTags.h"
#include "PlagueTaleGO/Audio/BoardAudioSubsystem.h"
#include "PlagueTaleGO/Progression/BoardLevelFlowSubsystem.h"
#include "PlagueTaleGO/Progression/BoardLevelSettings.h"

void UDefeatState::Enter()
{
	UE_LOG(LogPlagueTaleGO, Log, TEXT("[GameFlow] Défaite !"));

#if !UE_BUILD_SHIPPING
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Red, TEXT("DEFEAT"));
	}
#endif
	if (UBoardAudioSubsystem* Audio = UBoardAudioSubsystem::Get(this))
	{
		Audio->PlaySound2D(AudioTags::Game_Defeat);
	}

	UWorld* World = GetWorld();
	const float Delay = GetDefault<UBoardLevelSettings>()->DefeatRestartDelay;
	if (!World || Delay <= 0.f)
	{
		RestartLevel();
		return;
	}
	// Timer du monde : il s'arrête si le jeu est en pause, et disparaît avec la map
	World->GetTimerManager().SetTimer(RestartTimer, this, &UDefeatState::RestartLevel, Delay, false);
}

void UDefeatState::Exit()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RestartTimer);
	}
	Super::Exit();
}

void UDefeatState::RestartLevel()
{
	// Ignoré si un changement de niveau est déjà en cours (ex. Relancer cliqué pendant le délai)
	if (UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this))
	{
		LevelFlow->RestartLevel();
	}
}
