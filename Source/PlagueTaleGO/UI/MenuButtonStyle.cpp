#include "MenuButtonStyle.h"
#include "Engine/Font.h"
#include "UObject/ConstructorHelpers.h"

UMenuButtonStyle::UMenuButtonStyle()
{
	// Même police par défaut qu'un TextBlock UMG (Roboto du moteur)
	static ConstructorHelpers::FObjectFinder<UFont> DefaultFont(TEXT("/Engine/EngineFonts/Roboto"));
	if (DefaultFont.Succeeded())
	{
		Font = FSlateFontInfo(DefaultFont.Object, 32, FName("Bold"));
	}

	NormalBackground.DrawAs = ESlateBrushDrawType::NoDrawType;
	HighlightedBackground.DrawAs = ESlateBrushDrawType::NoDrawType;
	PressedBackground.DrawAs = ESlateBrushDrawType::NoDrawType;
}

FLinearColor UMenuButtonStyle::GetTextColor(const UMenuButtonStyle* Style, bool bHighlighted)
{
	if (Style)
	{
		return bHighlighted ? Style->HighlightedTextColor : Style->NormalTextColor;
	}
	return bHighlighted ? FLinearColor::White : FLinearColor(0.6f, 0.6f, 0.6f, 1.f);
}

FLinearColor UMenuButtonStyle::GetIconColor(const UMenuButtonStyle* Style, bool bHighlighted)
{
	if (Style)
	{
		return bHighlighted ? Style->HighlightedIconColor : Style->NormalIconColor;
	}
	return bHighlighted ? FLinearColor::White : FLinearColor(0.6f, 0.6f, 0.6f, 1.f);
}

float UMenuButtonStyle::GetOpacity(const UMenuButtonStyle* Style, bool bAvailable)
{
	constexpr float FallbackUnavailableOpacity = 0.4f;
	return bAvailable ? 1.f : (Style ? Style->UnavailableOpacity : FallbackUnavailableOpacity);
}
