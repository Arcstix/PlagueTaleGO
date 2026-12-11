#include "MenuWidgetStyle.h"
#include "BoardUIThemeSettings.h"
#include "UIThemeTags.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"

namespace
{
	const FLinearColor FallbackTextColor(0.6f, 0.6f, 0.6f, 1.f);
	const FLinearColor FallbackHighlightedTextColor(1.f, 1.f, 1.f, 1.f);
	constexpr float FallbackUnavailableOpacity = 0.4f;
}

UMenuWidgetStyle::UMenuWidgetStyle()
{
	TextStyle = UIThemeTags::Text_Button;
	TextColor = UIThemeTags::Color_Text;
	HighlightedTextColor = UIThemeTags::Color_TextHighlighted;

	NormalBackground.DrawAs = ESlateBrushDrawType::NoDrawType;
	HighlightedBackground.DrawAs = ESlateBrushDrawType::NoDrawType;
	PressedBackground.DrawAs = ESlateBrushDrawType::NoDrawType;
}

FLinearColor UMenuWidgetStyle::GetTextColor(const UMenuWidgetStyle* Style, bool bHighlighted)
{
	FLinearColor Color;
	if (Style && UBoardUIThemeSettings::FindColor(bHighlighted ? Style->HighlightedTextColor : Style->TextColor, Color))
	{
		return Color;
	}
	return bHighlighted ? FallbackHighlightedTextColor : FallbackTextColor;
}

float UMenuWidgetStyle::GetOpacity(const UMenuWidgetStyle* Style, bool bAvailable)
{
	return bAvailable ? 1.f : (Style ? Style->UnavailableOpacity : FallbackUnavailableOpacity);
}

void UMenuWidgetStyle::ApplyToText(const UMenuWidgetStyle* Style, UTextBlock* Text, bool bHighlighted)
{
	if (!Text)
	{
		return;
	}
	Text->SetColorAndOpacity(FSlateColor(GetTextColor(Style, bHighlighted)));
	FSlateFontInfo Font;
	if (Style && UBoardUIThemeSettings::FindFont(Style->TextStyle, Font))
	{
		Text->SetFont(Font);
	}
}

void UMenuWidgetStyle::ApplyToBackground(const UMenuWidgetStyle* Style, UBorder* Background, bool bHighlighted)
{
	if (!Style || !Background)
	{
		return;
	}
	Background->SetBrush(Style->GetBackground(bHighlighted));
	Background->SetPadding(Style->Padding);
}

FSlateBrush UMenuWidgetStyle::GetBackground(bool bHighlighted) const
{
	return bHighlighted
		? UBoardUIThemeSettings::TintBrush(HighlightedBackground, HighlightedBackgroundTint, HighlightedBackgroundOutline)
		: UBoardUIThemeSettings::TintBrush(NormalBackground, NormalBackgroundTint, NormalBackgroundOutline);
}

FSlateBrush UMenuWidgetStyle::GetPressedBackground() const
{
	return UBoardUIThemeSettings::TintBrush(PressedBackground, PressedBackgroundTint, PressedBackgroundOutline);
}
