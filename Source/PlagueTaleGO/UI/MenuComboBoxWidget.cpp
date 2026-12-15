#include "MenuComboBoxWidget.h"
#include "PlagueTaleGO/UI/Theme/MenuComboBoxStyle.h"
#include "PlagueTaleGO/Audio/AudioTags.h"
#include "Components/Border.h"
#include "Components/ComboBoxString.h"
#include "Components/TextBlock.h"

UMenuComboBoxWidget::UMenuComboBoxWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ChangeSound = AudioTags::Menu_OptionChange;
}

// Police et couleur de la valeur : lues uniquement à la création du widget Slate de la selectbox, donc avant Super
// (NativePreConstruct arrive trop tard). Les BindWidget sont déjà renseignés ici, Designer compris
TSharedRef<SWidget> UMenuComboBoxWidget::RebuildWidget()
{
	if (Style)
	{
		Style->ApplyConstructionProperties(ComboBox);
	}
	return Super::RebuildWidget();
}

void UMenuComboBoxWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	if (Label)
	{
		Label->SetText(LabelText);
	}
	ApplyVisuals();
}

void UMenuComboBoxWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	ComboBox->OnSelectionChanged.AddDynamic(this, &UMenuComboBoxWidget::HandleComboBoxSelectionChanged);
}

bool UMenuComboBoxWidget::Adjust(int32 Step)
{
	if (Step == 0)
	{
		return false;
	}
	const int32 NewIndex = ComboBox->GetSelectedIndex() + FMath::Sign(Step);
	if (!IsAvailable() || NewIndex < 0 || NewIndex >= ComboBox->GetOptionCount())
	{
		PlaySound(DeniedSound);
		return true;
	}
	ComboBox->SetSelectedIndex(NewIndex);
	PlaySound(ChangeSound);
	PlayPressAnimation();
	OnSelectionChanged.Broadcast(this, NewIndex);
	return true;
}

void UMenuComboBoxWidget::SetLabel(const FText& InLabel)
{
	LabelText = InLabel;
	if (Label)
	{
		Label->SetText(LabelText);
	}
}

void UMenuComboBoxWidget::SetOptions(const TArray<FString>& InOptions, int32 InSelectedIndex)
{
	// Souvent appelé depuis OnSelectionChanged (le propriétaire rafraîchit après avoir appliqué) : vider la liste pendant
	// que la liste déroulante se referme n'est pas sûr, on ne la reconstruit que si elle a changé
	bool bSameOptions = ComboBox->GetOptionCount() == InOptions.Num();
	for (int32 Index = 0; bSameOptions && Index < InOptions.Num(); ++Index)
	{
		bSameOptions = ComboBox->GetOptionAtIndex(Index) == InOptions[Index];
	}
	if (!bSameOptions)
	{
		ComboBox->ClearOptions();
		for (const FString& Option : InOptions)
		{
			ComboBox->AddOption(Option);
		}
	}
	if (!InOptions.IsEmpty())
	{
		ComboBox->SetSelectedIndex(FMath::Clamp(InSelectedIndex, 0, InOptions.Num() - 1));
	}
}

int32 UMenuComboBoxWidget::GetSelectedIndex() const
{
	return ComboBox->GetSelectedIndex();
}

// Direct = changement fait par le code (SetOptions, Adjust) : seul un choix du joueur dans la liste est relayé ici
void UMenuComboBoxWidget::HandleComboBoxSelectionChanged(FString SelectedItem, ESelectInfo::Type SelectionType)
{
	if (SelectionType == ESelectInfo::Direct)
	{
		return;
	}
	PlaySound(ChangeSound);
	OnSelectionChanged.Broadcast(this, ComboBox->GetSelectedIndex());
}

void UMenuComboBoxWidget::ApplyVisuals()
{
	const bool bIsHighlighted = IsHighlighted();
	SetRenderOpacity(UMenuWidgetStyle::GetOpacity(Style, IsAvailable()));
	ComboBox->SetIsEnabled(IsAvailable());
	UMenuWidgetStyle::ApplyToText(Style, Label, bIsHighlighted);
	UMenuWidgetStyle::ApplyToBackground(Style, Background, bIsHighlighted);
	if (Style)
	{
		Style->ApplyToComboBox(ComboBox);
	}
}
