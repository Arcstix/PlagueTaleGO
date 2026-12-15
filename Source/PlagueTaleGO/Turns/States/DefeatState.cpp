#include "DefeatState.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "EngineUtils.h"
#include "PlagueTaleGO/Board/BoardNode.h"
#include "PlagueTaleGO/Entities/Creature/CreaturePawn.h"
#include "PlagueTaleGO/Entities/Player/APlayerPawn.h"
#include "PlagueTaleGO/Turns/GameFlowSubsystem.h"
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
		Audio->StopAllLoops();   // ambiance de chasse
		Audio->PlaySound2D(AudioTags::Game_Defeat);
	}

	PlayPlayerFall();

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

void UDefeatState::PlayPlayerFall() const
{
	// Feedback seul (comme Hitman GO : la pièce attrapée est renversée) : la relance ci-dessus ne l'attend pas.
	// Le délai de relance (1,5 s par défaut) laisse la chute (~0,8 s) se jouer avant le fondu
	const UGameFlowSubsystem* GameFlow = GetOwner();
	APlayerPawn* Player = GameFlow ? GameFlow->GetPlayerPawn() : nullptr;
	if (!Player || !GetWorld())
	{
		return;
	}

	// Direction : celle où va la Créature qui l'attrape (sa tête est sur la case du joueur) ; le pion est renversé devant elle
	FVector Push = -Player->GetActorForwardVector();
	for (TActorIterator<ACreaturePawn> It(GetWorld()); It; ++It)
	{
		if (It->IsActive() && It->GetCurrentNode() == Player->GetCurrentNode())
		{
			Push = It->GetActorForwardVector();
			break;
		}
	}
	Player->PlayDefeatFall(Push);
}

void UDefeatState::RestartLevel()
{
	// Ignoré si un changement de niveau est déjà en cours (ex. Relancer cliqué pendant le délai)
	if (UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this))
	{
		LevelFlow->RestartLevel();
	}
}
