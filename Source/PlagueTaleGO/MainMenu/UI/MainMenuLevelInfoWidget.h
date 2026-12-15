#pragma once

#include "CoreMinimal.h"
#include "MainMenuScreenWidget.h"
#include "MainMenuLevelInfoWidget.generated.h"

class UMenuButtonWidget;
class UTextBlock;

/**
 * Panneau d'infos affiché pendant le rapprochement sur une zone : numéro, nom et état du niveau, Commencer / Quitter.
 * Navigation horizontale (Quitter à gauche, Commencer à droite, surligné par défaut) ; Échap = Quitter.
 * Mise en page dans WBP_LevelInfo. Futures infos (objectifs…) : recette dans MainMenu/CLAUDE.md.
 */
UCLASS(Abstract)
class PLAGUETALEGO_API UMainMenuLevelInfoWidget : public UMainMenuScreenWidget
{
	GENERATED_BODY()

public:
	UMainMenuLevelInfoWidget(const FObjectInitializer& ObjectInitializer);

	virtual void OnScreenShown() override;

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> StartButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> BackButton;

	// « Level 2 / 5 »
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LevelNumberText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LevelNameText;

	// « Completed » si le niveau est terminé, vide sinon
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StatusText;

private:
	UFUNCTION()
	void HandleStartClicked(UMenuButtonWidget* Button);

	UFUNCTION()
	void HandleBackClicked(UMenuButtonWidget* Button);

	void Refresh();
};
