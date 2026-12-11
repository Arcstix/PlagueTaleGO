// Fill out your copyright notice in the Description page of Project Settings.


#include "StartState.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Audio/AudioTags.h"
#include "PlagueTaleGO/Audio/BoardAudioSubsystem.h"
#include "PlagueTaleGO/Camera/BoardCameraRig.h"
#include "PlagueTaleGO/Player/BoardPlayerController.h"
#include "PlagueTaleGO/Progression/BoardLevelFlowSubsystem.h"
#include "Engine/World.h"

void UStartState::Enter()
{
	if (!TryPlayLevelEntry())
	{
		Finish();
	}
}

void UStartState::Exit()
{
	if (CameraRig)
	{
		CameraRig->OnEntryAnimationFinished.RemoveDynamic(this, &UStartState::HandleEntryAnimationFinished);
		CameraRig = nullptr;
	}
	Super::Exit();
}

bool UStartState::TryPlayLevelEntry()
{
	UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this);
	if (!LevelFlow || !LevelFlow->ConsumeLevelEntry())
	{
		return false;
	}

	const UWorld* World = GetWorld();
	const ABoardPlayerController* Controller = World ? Cast<ABoardPlayerController>(World->GetFirstPlayerController()) : nullptr;
	ABoardCameraRig* Rig = Controller ? Controller->GetCameraRig() : nullptr;
	if (!Rig)
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[GameFlow] Pas de ABoardCameraRig : animation d'entrée du niveau ignorée."));
		return false;
	}

	// Abonnement avant le lancement : le délégué ne doit jamais partir sans écouteur
	CameraRig = Rig;
	CameraRig->OnEntryAnimationFinished.AddDynamic(this, &UStartState::HandleEntryAnimationFinished);
	if (!CameraRig->PlayEntryAnimation())
	{
		return false;
	}

	if (UBoardAudioSubsystem* Audio = UBoardAudioSubsystem::Get(this))
	{
		Audio->PlaySound2D(AudioTags::Game_LevelEntry);
	}
	UE_LOG(LogPlagueTaleGO, Log, TEXT("[GameFlow] Animation d'entrée du niveau."));
	return true;
}

void UStartState::HandleEntryAnimationFinished()
{
	Finish();
}
