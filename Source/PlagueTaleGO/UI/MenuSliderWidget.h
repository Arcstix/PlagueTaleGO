#pragma once

#include "CoreMinimal.h"
#include "MenuNavigableWidget.h"
#include "MenuSliderWidget.generated.h"

class UBorder;
class UMenuSliderStyle;
class UMenuSliderWidget;
class USlider;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMenuSliderChanged, UMenuSliderWidget*, SliderWidget, float, NewValue);

/**
 * Ligne slider des menus : « Libellé  [====|----]  70 % », une valeur entre 0 et 1 par pas réguliers (ex. volume).
 * Clavier : l'écran parent transmet ← → (Adjust, un pas). Souris : glisser le slider, la valeur est arrondie au pas.
 * Ne connaît aucun réglage : le propriétaire règle la valeur (SetValue) et réagit à OnValueChanged.
 * WBP_MenuSlider : Border « Background » (Visible, reçoit le survol) > TextBlock « Label » (optionnel), Slider « Slider »
 * (Is Focusable décoché), TextBlock « Value » (optionnel).
 */
UCLASS(Abstract)
class PLAGUETALEGO_API UMenuSliderWidget : public UMenuNavigableWidget
{
	GENERATED_BODY()

public:
	UMenuSliderWidget(const FObjectInitializer& ObjectInitializer);

	virtual bool Adjust(int32 Step) override;

	void SetLabel(const FText& InLabel);

	// Nombre de pas entre 0 et 1 (10 = pas de 10 %)
	void SetStepCount(int32 InStepCount);

	// Arrondie au pas, sans déclencher OnValueChanged
	void SetValue(float InValue);

	UFUNCTION(BlueprintPure, Category = "UI")
	float GetValue() const { return CurrentValue; }

	UPROPERTY(BlueprintAssignable, Category = "UI")
	FOnMenuSliderChanged OnValueChanged;

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeOnInitialized() override;
	virtual void ApplyVisuals() override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UBorder> Background;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Label;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USlider> Slider;

	// Valeur en pourcentage
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Value;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI", meta = (ToolTip = "Text shown on the left of the slider."))
	FText LabelText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI", meta = (ClampMin = "1", ToolTip = "Number of steps between 0% and 100% (10 = steps of 10%). Can be overridden by the owner."))
	int32 StepCount = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI", meta = (ToolTip = "Look of the row (text role and colors of the texts, backgrounds of the Background border) and of the slider. Empty = layout of the WBP."))
	TObjectPtr<UMenuSliderStyle> Style;

	UPROPERTY(EditAnywhere, Category = "Audio", meta = (Categories = "Audio", ToolTip = "Played at each step while the value changes. Empty = silent."))
	FGameplayTag ChangeSound;

private:
	UFUNCTION()
	void HandleSliderValueChanged(float NewValue);

	float SnapToStep(float InValue) const;
	void CommitValue(float NewValue);
	void RefreshValue();

	float CurrentValue = 1.f;
};
