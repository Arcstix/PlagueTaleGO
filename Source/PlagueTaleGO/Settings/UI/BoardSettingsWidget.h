#pragma once

#include "CoreMinimal.h"
#include "PlagueTaleGO/UI/MenuScreenWidget.h"
#include "BoardSettingsWidget.generated.h"

class UMenuButtonWidget;
class UMenuOptionWidget;
class UPanelWidget;

/**
 * Panneau des paramètres (inspiré de Hitman GO) : mode d'affichage, résolution, une ligne de volume par canal.
 * Tout s'applique et se sauvegarde dès qu'une valeur change. Ne dépend d'aucun menu : affiché par AMainMenuHUD
 * (écran Settings), réutilisable ailleurs ; son bouton Retour diffuse OnBackRequested.
 * Les lignes de volume sont générées depuis Project Settings > Board Audio > Volume Channels.
 * La résolution et le mode d'affichage n'ont aucun effet en PIE : tester en Standalone Game.
 */
UCLASS(Abstract)
class PLAGUETALEGO_API UBoardSettingsWidget : public UMenuScreenWidget
{
	GENERATED_BODY()

public:
	virtual void OnScreenShown() override;

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuOptionWidget> WindowModeOption;

	// Indisponible en plein écran sans bordure (la fenêtre prend la résolution du bureau)
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuOptionWidget> ResolutionOption;

	// Conteneur (Vertical Box…) des lignes de volume générées
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> VolumeList;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> BackButton;

	UPROPERTY(EditDefaultsOnly, Category = "UI", meta = (ToolTip = "Row created in Volume List for each volume channel (WBP_MenuOption)."))
	TSubclassOf<UMenuOptionWidget> VolumeOptionClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI", meta = (ClampMin = "1", ToolTip = "Number of steps between 0% and 100% on a volume row."))
	int32 VolumeSteps = 10;

private:
	UFUNCTION()
	void HandleWindowModeChanged(UMenuOptionWidget* Option, int32 NewIndex);

	UFUNCTION()
	void HandleResolutionChanged(UMenuOptionWidget* Option, int32 NewIndex);

	UFUNCTION()
	void HandleVolumeChanged(UMenuOptionWidget* Option, int32 NewIndex);

	UFUNCTION()
	void HandleBackClicked(UMenuButtonWidget* Button);

	void BuildVolumeRows();
	void RefreshDisplayOptions();
	void RefreshVolumeOptions();
	void ApplyDisplaySettings();

	UPROPERTY()
	TArray<TObjectPtr<UMenuOptionWidget>> VolumeOptions;

	// Résolutions proposées, même ordre que les valeurs de ResolutionOption
	TArray<FIntPoint> Resolutions;
};
