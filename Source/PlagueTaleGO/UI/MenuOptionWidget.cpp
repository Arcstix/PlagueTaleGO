#include "MenuOptionWidget.h"
#include "MenuButtonStyle.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Audio/AudioTags.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

UMenuOptionWidget::UMenuOptionWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ChangeSound = AudioTags::Menu_OptionChange;
}

void UMenuOptionWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	if (Label)
	{
		Label->SetText(LabelText);
	}
	ApplyVisuals();
}

void UMenuOptionWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (PreviousButton->GetIsFocusable() || NextButton->GetIsFocusable())
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[UI] %s : décocher « Is Focusable » sur PreviousButton et NextButton, sinon le clavier ne fonctionne plus après un clic."), *GetNameSafe(GetClass()));
	}
	PreviousButton->OnClicked.AddDynamic(this, &UMenuOptionWidget::HandlePreviousClicked);
	NextButton->OnClicked.AddDynamic(this, &UMenuOptionWidget::HandleNextClicked);
}

bool UMenuOptionWidget::Adjust(int32 Step)
{
	if (Step == 0)
	{
		return false;
	}
	const int32 NewIndex = SelectedIndex + FMath::Sign(Step);
	if (!IsAvailable() || !Values.IsValidIndex(NewIndex))
	{
		PlaySound(DeniedSound);
		return true;
	}
	SelectedIndex = NewIndex;
	RefreshValue();
	PlaySound(ChangeSound);
	OnValueChanged.Broadcast(this, SelectedIndex);
	return true;
}

void UMenuOptionWidget::SetLabel(const FText& InLabel)
{
	LabelText = InLabel;
	if (Label)
	{
		Label->SetText(LabelText);
	}
}

void UMenuOptionWidget::SetValues(const TArray<FText>& InValues, int32 InSelectedIndex)
{
	Values = InValues;
	SetSelectedIndex(InSelectedIndex);
}

void UMenuOptionWidget::SetSelectedIndex(int32 InIndex)
{
	SelectedIndex = Values.IsEmpty() ? INDEX_NONE : FMath::Clamp(InIndex, 0, Values.Num() - 1);
	RefreshValue();
}

void UMenuOptionWidget::HandlePreviousClicked()
{
	Adjust(-1);
}

void UMenuOptionWidget::HandleNextClicked()
{
	Adjust(1);
}

void UMenuOptionWidget::RefreshValue()
{
	Value->SetText(Values.IsValidIndex(SelectedIndex) ? Values[SelectedIndex] : FText::GetEmpty());
}

void UMenuOptionWidget::ApplyVisuals()
{
	const FSlateColor TextColor(UMenuButtonStyle::GetTextColor(Style, IsHighlighted()));
	SetRenderOpacity(UMenuButtonStyle::GetOpacity(Style, IsAvailable()));
	if (Label)
	{
		Label->SetColorAndOpacity(TextColor);
	}
	Value->SetColorAndOpacity(TextColor);

	if (!Style)
	{
		return;
	}
	if (Label)
	{
		Label->SetFont(Style->Font);
	}
	Value->SetFont(Style->Font);
	if (Background)
	{
		Background->SetBrush(IsHighlighted() ? Style->HighlightedBackground : Style->NormalBackground);
		Background->SetPadding(Style->Padding);
	}
}
