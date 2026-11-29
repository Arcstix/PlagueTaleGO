#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "BoardHUD.generated.h"

class UBoardLevelEndWidget;
class UGameFlowState;

/**
 * Interface d'un niveau de plateau (HUD Class du GameMode) : crée les widgets, ne décide d'aucune règle de jeu.
 * Observe UGameFlowSubsystem::OnStateChanged : écran de fin à la victoire. Lance le fondu d'entrée du niveau.
 */
UCLASS()
class PLAGUETALEGO_API ABoardHUD : public AHUD
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, Category = "UI", meta = (ToolTip = "Screen shown when the level is won (WBP_LevelEnd)."))
	TSubclassOf<UBoardLevelEndWidget> LevelEndWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI", meta = (ClampMin = "0", Units = "Seconds", ToolTip = "Delay between the victory and the level end screen."))
	float LevelEndDelay = 1.f;

private:
	UFUNCTION()
	void HandleGameFlowStateChanged(UGameFlowState* NewState);

	void ShowLevelEnd();

	UPROPERTY()
	TObjectPtr<UBoardLevelEndWidget> LevelEndWidget;

	FTimerHandle LevelEndTimer;
};
