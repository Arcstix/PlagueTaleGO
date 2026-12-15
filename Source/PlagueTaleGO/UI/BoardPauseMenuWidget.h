#pragma once

#include "CoreMinimal.h"
#include "MenuScreenWidget.h"
#include "BoardPauseMenuWidget.generated.h"

class ABoardHUD;
class UMenuButtonWidget;
class UTextBlock;

/**
 * Menu pause (inspiré de Hitman GO) : numéro et nom du niveau ; Fermer, Relancer, Menu (sélection des niveaux),
 * niveau précédent / suivant, grisés si la progression ne le permet pas (son de refus).
 * Navigation clavier horizontale par défaut, ordre : Fermer, Relancer, Menu, Précédent, Suivant. Fermer et Échap → OnBackRequested.
 * Mise en page dans WBP_PauseMenu (Background Blur plein écran en racine). Les demandes passent par ABoardHUD.
 */
UCLASS(Abstract)
class PLAGUETALEGO_API UBoardPauseMenuWidget : public UMenuScreenWidget
{
	GENERATED_BODY()

public:
	UBoardPauseMenuWidget(const FObjectInitializer& ObjectInitializer);

	virtual void OnScreenShown() override;

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> ResumeButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> RestartButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> MenuButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> PreviousLevelButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> NextLevelButton;

	// « 02 / 05 », vide sur une map hors séquence
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LevelNumberText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LevelNameText;

private:
	UFUNCTION()
	void HandleResumeClicked(UMenuButtonWidget* Button);

	UFUNCTION()
	void HandleRestartClicked(UMenuButtonWidget* Button);

	UFUNCTION()
	void HandleMenuClicked(UMenuButtonWidget* Button);

	UFUNCTION()
	void HandlePreviousLevelClicked(UMenuButtonWidget* Button);

	UFUNCTION()
	void HandleNextLevelClicked(UMenuButtonWidget* Button);

	void Refresh();
	void OpenRelativeLevel(int32 Offset) const;
	ABoardHUD* GetBoardHUD() const;
};
