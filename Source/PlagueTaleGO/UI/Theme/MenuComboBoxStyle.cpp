#include "MenuComboBoxStyle.h"
#include "BoardUIThemeSettings.h"
#include "Components/ComboBoxString.h"

void UMenuComboBoxStyle::ApplyConstructionProperties(UComboBoxString* ComboBox) const
{
	if (!ComboBox)
	{
		return;
	}
	// Font et ForegroundColor n'ont pas de setter (lus uniquement par SComboBox à sa création) : accès direct obligatoire
	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	FSlateFontInfo Font;
	if (UBoardUIThemeSettings::FindFont(ValueTextStyle.IsValid() ? ValueTextStyle : TextStyle, Font))
	{
		ComboBox->Font = Font;
	}
	FLinearColor Color;
	if (UBoardUIThemeSettings::FindColor(ValueTextColor, Color))
	{
		ComboBox->ForegroundColor = FSlateColor(Color);
	}
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
}

void UMenuComboBoxStyle::ApplyToComboBox(UComboBoxString* ComboBox) const
{
	if (!ComboBox)
	{
		return;
	}
	if (bOverrideComboBoxStyle)
	{
		ComboBox->SetWidgetStyle(ComboBoxStyle);
	}

	FTableRowStyle Items = bOverrideItemStyle ? ItemStyle : ComboBox->GetItemStyle();
	bool bItemsChanged = bOverrideItemStyle;
	FLinearColor Color;
	if (UBoardUIThemeSettings::FindColor(ListTextColor, Color))
	{
		Items.SetTextColor(FSlateColor(Color));
		bItemsChanged = true;
	}
	if (UBoardUIThemeSettings::FindColor(ListSelectedTextColor, Color))
	{
		Items.SetSelectedTextColor(FSlateColor(Color));
		bItemsChanged = true;
	}
	if (bItemsChanged)
	{
		ComboBox->SetItemStyle(Items);
	}
}

#if WITH_EDITOR
void UMenuComboBoxStyle::ResetComboBoxStylesToEngineDefault()
{
	Modify();
	const UComboBoxString* DefaultComboBox = GetDefault<UComboBoxString>();
	ComboBoxStyle = DefaultComboBox->GetWidgetStyle();
	ItemStyle = DefaultComboBox->GetItemStyle();
	bOverrideComboBoxStyle = true;
	bOverrideItemStyle = true;
	UBoardUIThemeSettings::OnThemeChanged().Broadcast();
}
#endif
