#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BoardGameHUDWidget.generated.h"

class ABoardHUD;
class UMenuButtonWidget;

/**
 * Interface en jeu, discrète : boutons icônes Pause et Relancer (souris uniquement, relance sans confirmation).
 * Mise en page dans WBP_GameHUD (racine Not Hit-Testable : les clics hors des boutons atteignent le plateau).
 * Les boutons transmettent leur demande à ABoardHUD, qui décide.
 */
UCLASS(Abstract)
class PLAGUETALEGO_API UBoardGameHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// Hidden plutôt que Collapsed : le bouton Relancer garde sa place
	void SetPauseButtonVisible(bool bVisible);

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> PauseButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> RestartButton;

private:
	UFUNCTION()
	void HandlePauseClicked(UMenuButtonWidget* Button);

	UFUNCTION()
	void HandleRestartClicked(UMenuButtonWidget* Button);

	ABoardHUD* GetBoardHUD() const;
};
