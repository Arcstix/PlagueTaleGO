#include "MenuSliderWidget.h"
#include "PlagueTaleGO/UI/Theme/MenuSliderStyle.h"
#include "PlagueTaleGO/Audio/AudioTags.h"
#include "Components/Border.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"

UMenuSliderWidget::UMenuSliderWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ChangeSound = AudioTags::Menu_OptionChange;
}

void UMenuSliderWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	if (Label)
	{
		Label->SetText(LabelText);
	}
	ApplyVisuals();
}

void UMenuSliderWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	Slider->SetMinValue(0.f);
	Slider->SetMaxValue(1.f);
	SetStepCount(StepCount);
	Slider->OnValueChanged.AddDynamic(this, &UMenuSliderWidget::HandleSliderValueChanged);
}

bool UMenuSliderWidget::Adjust(int32 Step)
{
	if (Step == 0)
	{
		return false;
	}
	const float NewValue = SnapToStep(CurrentValue + FMath::Sign(Step) / static_cast<float>(StepCount));
	if (!IsAvailable() || FMath::IsNearlyEqual(NewValue, CurrentValue))
	{
		PlaySound(DeniedSound);
		return true;
	}
	Slider->SetValue(NewValue);
	CommitValue(NewValue);
	PlayPressAnimation();
	return true;
}

void UMenuSliderWidget::SetLabel(const FText& InLabel)
{
	LabelText = InLabel;
	if (Label)
	{
		Label->SetText(LabelText);
	}
}

void UMenuSliderWidget::SetStepCount(int32 InStepCount)
{
	StepCount = FMath::Max(1, InStepCount);
	Slider->SetStepSize(1.f / StepCount);
	SetValue(CurrentValue);
}

void UMenuSliderWidget::SetValue(float InValue)
{
	CurrentValue = SnapToStep(InValue);
	Slider->SetValue(CurrentValue);
	RefreshValue();
}

// Le slider envoie une valeur continue pendant le glisser : on la ramène au pas le plus proche
void UMenuSliderWidget::HandleSliderValueChanged(float NewValue)
{
	if (!IsAvailable())
	{
		Slider->SetValue(CurrentValue);
		return;
	}
	const float SnappedValue = SnapToStep(NewValue);
	if (!FMath::IsNearlyEqual(SnappedValue, NewValue))
	{
		Slider->SetValue(SnappedValue);
	}
	if (!FMath::IsNearlyEqual(SnappedValue, CurrentValue))
	{
		CommitValue(SnappedValue);
	}
}

float UMenuSliderWidget::SnapToStep(float InValue) const
{
	return FMath::Clamp(FMath::RoundToFloat(InValue * StepCount) / StepCount, 0.f, 1.f);
}

void UMenuSliderWidget::CommitValue(float NewValue)
{
	CurrentValue = NewValue;
	RefreshValue();
	PlaySound(ChangeSound);
	OnValueChanged.Broadcast(this, CurrentValue);
}

void UMenuSliderWidget::RefreshValue()
{
	if (Value)
	{
		Value->SetText(FText::AsPercent(CurrentValue));
	}
}

void UMenuSliderWidget::ApplyVisuals()
{
	const bool bIsHighlighted = IsHighlighted();
	SetRenderOpacity(UMenuWidgetStyle::GetOpacity(Style, IsAvailable()));
	UMenuWidgetStyle::ApplyToText(Style, Label, bIsHighlighted);
	UMenuWidgetStyle::ApplyToText(Style, Value, bIsHighlighted);
	UMenuWidgetStyle::ApplyToBackground(Style, Background, bIsHighlighted);
	if (Style)
	{
		Style->ApplyToSlider(Slider);
	}
}
