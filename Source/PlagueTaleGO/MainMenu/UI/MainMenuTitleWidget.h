#pragma once

#include "CoreMinimal.h"
#include "MainMenuScreenWidget.h"
#include "MainMenuTitleWidget.generated.h"

class UMenuButtonWidget;

/**
 * Écran titre : Jouer, Paramètres (point d'accroche du futur menu), Quitter.
 * Mise en page dans WBP_MainMenuTitle ; le titre et le décor sont libres (le fond est la scène 3D).
 */
UCLASS(Abstract)
class PLAGUETALEGO_API UMainMenuTitleWidget : public UMainMenuScreenWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> PlayButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> SettingsButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> QuitButton;

private:
	UFUNCTION()
	void HandlePlayClicked(UMenuButtonWidget* Button);

	UFUNCTION()
	void HandleSettingsClicked(UMenuButtonWidget* Button);

	UFUNCTION()
	void HandleQuitClicked(UMenuButtonWidget* Button);
};
