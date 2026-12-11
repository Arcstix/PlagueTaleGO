// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "PlagueTaleGO/Turns/GameFlowState.h"
#include "StartState.generated.h"

class ABoardCameraRig;

/**
 * Premier état de la partie : joue l'animation d'entrée du niveau (zoom de la caméra + son), puis finit.
 * Finit immédiatement à la relance d'un niveau, ou sans animation possible (pas de rig, animation désactivée).
 * N'accepte aucune entrée : le joueur ne peut agir qu'une fois l'animation terminée.
 */
UCLASS()
class PLAGUETALEGO_API UStartState : public UGameFlowState
{
	GENERATED_BODY()

public:
	virtual void Enter() override;
	virtual void Exit() override;

private:
	bool TryPlayLevelEntry();

	UFUNCTION()
	void HandleEntryAnimationFinished();

	UPROPERTY()
	TObjectPtr<ABoardCameraRig> CameraRig;
};
