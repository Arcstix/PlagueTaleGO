// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "PlagueTaleGO/Turns/GameFlowState.h"
#include "EnemyTurnState.generated.h"

class ACreaturePawn;

/**
 * Tour ennemi : TOUTES les Créatures jouent en même temps.
 * L'état les lance toutes, puis attend que la dernière ait diffusé OnTurnFinished avant de Finish().
 * Il ne sait rien de ce que fait chaque Créature (Patrol, détection, Chase) : c'est elle qui décide.
 */
UCLASS()
class PLAGUETALEGO_API UEnemyTurnState : public UGameFlowState
{
	GENERATED_BODY()

public:
	virtual void Enter() override;
	virtual void Exit() override;

private:
	UFUNCTION()
	void HandleCreatureTurnFinished(ACreaturePawn* Creature);
	
	// Toutes les Créatures du niveau (abonnées pendant le tour)
	UPROPERTY()
	TArray<TObjectPtr<ACreaturePawn>> Creatures;

	// Celles qui n'ont pas encore fini leur tour
	UPROPERTY()
	TArray<TObjectPtr<ACreaturePawn>> PendingCreatures;

	// Vrai pendant le lancement : une Créature qui finit tout de suite ne doit pas terminer l'état
	// avant que les autres aient été lancées
	bool bStarting = false;
};
