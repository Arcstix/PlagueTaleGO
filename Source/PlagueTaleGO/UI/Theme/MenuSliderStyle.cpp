#include "MenuSliderStyle.h"
#include "BoardUIThemeSettings.h"
#include "Components/Slider.h"

void UMenuSliderStyle::ApplyToSlider(USlider* Slider) const
{
	if (!Slider)
	{
		return;
	}
	if (bOverrideSliderStyle)
	{
		Slider->SetWidgetStyle(SliderStyle);
	}
	FLinearColor Color;
	if (UBoardUIThemeSettings::FindColor(BarColor, Color))
	{
		Slider->SetSliderBarColor(Color);
	}
	if (UBoardUIThemeSettings::FindColor(HandleColor, Color))
	{
		Slider->SetSliderHandleColor(Color);
	}
}

#if WITH_EDITOR
void UMenuSliderStyle::ResetSliderStyleToEngineDefault()
{
	Modify();
	SliderStyle = GetDefault<USlider>()->GetWidgetStyle();
	bOverrideSliderStyle = true;
	UBoardUIThemeSettings::OnThemeChanged().Broadcast();
}
#endif
