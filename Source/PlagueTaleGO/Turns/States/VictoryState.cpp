// Fill out your copyright notice in the Description page of Project Settings.


#include "VictoryState.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Audio/AudioTags.h"
#include "PlagueTaleGO/Audio/BoardAudioSubsystem.h"
#include "PlagueTaleGO/Progression/BoardLevelFlowSubsystem.h"

void UVictoryState::Enter()
{
	UE_LOG(LogPlagueTaleGO, Log, TEXT("[GameFlow] Victoire !"));

	if (UBoardAudioSubsystem* Audio = UBoardAudioSubsystem::Get(this))
	{
		Audio->StopAllLoops();   // ambiance de chasse
		Audio->PlaySound2D(AudioTags::Game_Victory);
	}
	// L'écran de fin est affiché par ABoardHUD, qui observe le changement d'état
	if (UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this))
	{
		LevelFlow->MarkCurrentLevelCompleted();
	}
}
