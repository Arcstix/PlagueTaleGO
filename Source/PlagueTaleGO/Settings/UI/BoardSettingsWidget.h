#pragma once

#include "CoreMinimal.h"
#include "PlagueTaleGO/UI/MenuScreenWidget.h"
#include "BoardSettingsWidget.generated.h"

class UMenuButtonWidget;
class UMenuComboBoxWidget;
class UMenuOptionWidget;
class UMenuSliderWidget;
class UPanelWidget;

/**
 * Panneau des paramètres (inspiré de Hitman GO) : mode d'affichage (◀ ▶), résolution (selectbox), un slider de volume par canal.
 * Tout s'applique et se sauvegarde dès qu'une valeur change. Ne dépend d'aucun menu : affiché par AMainMenuHUD
 * (écran Settings), réutilisable ailleurs ; son bouton Retour diffuse OnBackRequested.
 * Les sliders de volume sont générés depuis Project Settings > Board Audio > Volume Channels.
 * La résolution et le mode d'affichage n'ont aucun effet en PIE : tester en Standalone Game.
 */
UCLASS(Abstract)
class PLAGUETALEGO_API UBoardSettingsWidget : public UMenuScreenWidget
{
	GENERATED_BODY()

public:
	UBoardSettingsWidget(const FObjectInitializer& ObjectInitializer);

	virtual void OnScreenShown() override;

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuOptionWidget> WindowModeOption;

	// Indisponible en plein écran sans bordure (la fenêtre prend la résolution du bureau)
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuComboBoxWidget> ResolutionComboBox;

	// Conteneur (Vertical Box…) des sliders de volume générés
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> VolumeList;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> BackButton;

	UPROPERTY(EditDefaultsOnly, Category = "UI", meta = (ToolTip = "Slider created in Volume List for each volume channel (WBP_MenuSlider)."))
	TSubclassOf<UMenuSliderWidget> VolumeSliderClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI", meta = (ClampMin = "1", ToolTip = "Number of steps between 0% and 100% on a volume slider."))
	int32 VolumeSteps = 10;

	// Les résolutions plus grandes que l'écran sont retirées ; la résolution actuelle est toujours proposée
	UPROPERTY(EditDefaultsOnly, Category = "UI", meta = (ToolTip = "Resolutions offered in the select box. Resolutions larger than the screen are hidden. Empty = every resolution supported by the screen."))
	TArray<FIntPoint> ResolutionPresets;

private:
	UFUNCTION()
	void HandleWindowModeChanged(UMenuOptionWidget* Option, int32 NewIndex);

	UFUNCTION()
	void HandleResolutionChanged(UMenuComboBoxWidget* ComboBoxWidget, int32 NewIndex);

	UFUNCTION()
	void HandleVolumeChanged(UMenuSliderWidget* SliderWidget, float NewValue);

	UFUNCTION()
	void HandleBackClicked(UMenuButtonWidget* Button);

	void BuildVolumeSliders();
	void RefreshDisplayOptions();
	void RefreshVolumeSliders();
	void ApplyDisplaySettings();

	UPROPERTY()
	TArray<TObjectPtr<UMenuSliderWidget>> VolumeSliders;

	// Résolutions proposées, même ordre que les options de ResolutionComboBox
	TArray<FIntPoint> Resolutions;
};
