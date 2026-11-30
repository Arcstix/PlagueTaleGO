#pragma once

#include "CoreMinimal.h"
#include "MainMenuScreenWidget.h"
#include "MainMenuLevelSelectWidget.generated.h"

class AMenuLevelNode;
class UMenuButtonWidget;
class UTextBlock;

/**
 * Écran de sélection des niveaux (vue du rail) : flèches haut / bas, retour au titre, nom du niveau sélectionné.
 * Haut / bas au clavier déplacent la sélection sur le rail (pas de boutons à parcourir).
 * Mise en page dans WBP_LevelSelect ; les zones vides laissent passer les clics vers les zones 3D des niveaux.
 */
UCLASS(Abstract)
class PLAGUETALEGO_API UMainMenuLevelSelectWidget : public UMainMenuScreenWidget
{
	GENERATED_BODY()

public:
	virtual void OnScreenShown() override;
	virtual bool HandleNavigate(FIntPoint Direction) override;
	virtual bool HandleConfirm() override;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	// Flèche du haut : niveau suivant
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> NextLevelButton;

	// Flèche du bas : niveau précédent
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> PreviousLevelButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMenuButtonWidget> BackButton;

	// « Level 2 - Name » du niveau sélectionné
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LevelNameText;

private:
	UFUNCTION()
	void HandleNextClicked(UMenuButtonWidget* Button);

	UFUNCTION()
	void HandlePreviousClicked(UMenuButtonWidget* Button);

	UFUNCTION()
	void HandleBackClicked(UMenuButtonWidget* Button);

	UFUNCTION()
	void HandleSelectionChanged(AMenuLevelNode* SelectedNode);

	void Refresh();
};
