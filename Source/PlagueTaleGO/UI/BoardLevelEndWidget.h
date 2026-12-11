#pragma once

#include "CoreMinimal.h"
#include "MenuScreenWidget.h"
#include "BoardLevelEndWidget.generated.h"

class UMenuButtonWidget;
class UTextBlock;

/**
 * Écran de fin de niveau : logique des boutons Recommencer / Menu / Suivant et texte d'infos du niveau.
 * La mise en page vit dans le WBP enfant (WBP_LevelEnd), qui doit contenir des widgets portant les noms des BindWidget.
 * Boutons = WBP_MenuButton / WBP_MenuIconButton : apparence, sons et animations du thème comme dans les menus.
 * Écran (UMenuScreenWidget) affiché par ABoardHUD::ShowScreen : animation d'apparition optionnelle ShowAnim, comme les menus.
 * Les boutons et le texte sont à jour avant qu'elle ne démarre.
 */
UCLASS(Abstract)
class PLAGUETALEGO_API UBoardLevelEndWidget : public UMenuScreenWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> RestartButton;

	// Indisponible (grisé, son de refus) tant qu'aucune map de menu n'est réglée (Project Settings > Game > Board Levels)
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> MenuButton;

	// Caché au dernier niveau de la séquence et sur une map hors séquence
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> NextButton;

	// Zone d'infos : « Level 2 / 5 - Name »
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LevelInfoText;

private:
	UFUNCTION()
	void HandleRestartClicked(UMenuButtonWidget* Button);

	UFUNCTION()
	void HandleMenuClicked(UMenuButtonWidget* Button);

	UFUNCTION()
	void HandleNextClicked(UMenuButtonWidget* Button);

	void Refresh();

	// Un seul choix : le fondu laisserait le temps de cliquer un autre bouton
	bool TryConsumeChoice();

	bool bChoiceMade = false;
};
