#pragma once

#include "CoreMinimal.h"
#include "PlagueTaleGO/Turns/GameFlowState.h"
#include "DefeatState.generated.h"

/**
 * Fin de partie : le joueur est attrapé. État terminal.
 * Relance automatiquement le niveau après DefeatRestartDelay (Project Settings > Board Levels), comme Hitman GO.
 * L'interface (bouton Pause caché, Relancer pour passer le délai) est gérée par ABoardHUD.
 */
UCLASS()
class PLAGUETALEGO_API UDefeatState : public UGameFlowState
{
	GENERATED_BODY()

public:
	virtual void Enter() override;
	virtual void Exit() override;

private:
	void RestartLevel();

	FTimerHandle RestartTimer;
};
