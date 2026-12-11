// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "PlagueTaleGO/Turns/GameFlowState.h"
#include "PlayerMoveState.generated.h"

class ABoardPawn;

UCLASS()
class PLAGUETALEGO_API UPlayerMoveState : public UGameFlowState
{
	GENERATED_BODY()

public:
	virtual void Enter() override;
	virtual void Exit() override;
	virtual bool HandleIntent(const FPlayerIntent& Intent) override;

	// Le joueur peut cliquer tant que son déplacement n'a pas commencé
	virtual bool AllowsPlayerInput() const override { return !bMoveInProgress; }

	virtual bool IsNodeSelectable(ABoardNode* Node) const override;

private:
	
	UFUNCTION()
	void HandleMoveFinished(ABoardPawn* MovedPawn);

	// --- Feedback : liens accessibles ---
	// Allume en néon le trait entre la case du joueur et chaque voisine où il peut aller (CanMovePawn == Accepted)
	void ShowReachableLinks() const;
	// Éteint tous les traits (début du déplacement, sortie de l'état)
	void HideReachableLinks() const;

	bool bMoveInProgress = false;
};
