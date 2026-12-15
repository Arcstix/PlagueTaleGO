#pragma once

#include "CoreMinimal.h"
#include "MenuWidgetStyle.h"
#include "Styling/SlateTypes.h"
#include "MenuSliderStyle.generated.h"

class USlider;

/**
 * Apparence des lignes slider (UMenuSliderWidget) : celle de UMenuWidgetStyle (libellé, valeur, fond de la ligne),
 * plus la barre et la poignée du slider.
 */
UCLASS(BlueprintType)
class PLAGUETALEGO_API UMenuSliderStyle : public UMenuWidgetStyle
{
	GENERATED_BODY()

public:
	void ApplyToSlider(USlider* Slider) const;

#if WITH_EDITOR
	// Point de départ pour un nouveau style : celui d'un Slider UMG neuf
	UFUNCTION(CallInEditor, Category = "Slider")
	void ResetSliderStyleToEngineDefault();
#endif

	// --- Slider ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slider", meta = (InlineEditConditionToggle))
	bool bOverrideSliderStyle = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slider", meta = (EditCondition = "bOverrideSliderStyle", ToolTip = "Bar and handle images (9-slice, texture or material) and bar thickness. Unchecked = style set in the WBP."))
	FSliderStyle SliderStyle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slider", meta = (Categories = "UI.Color", ToolTip = "Palette color of the bar. Empty = color set in the WBP."))
	FGameplayTag BarColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slider", meta = (Categories = "UI.Color", ToolTip = "Palette color of the handle. Empty = color set in the WBP."))
	FGameplayTag HandleColor;
};
