#include "MenuButtonStyle.h"
#include "BoardUIThemeSettings.h"
#include "UIThemeTags.h"

UMenuButtonStyle::UMenuButtonStyle()
{
	IconColor = UIThemeTags::Color_Text;
	HighlightedIconColor = UIThemeTags::Color_TextHighlighted;
}

FLinearColor UMenuButtonStyle::GetIconColor(const UMenuButtonStyle* Style, bool bHighlighted)
{
	FLinearColor Color;
	if (Style && UBoardUIThemeSettings::FindColor(bHighlighted ? Style->HighlightedIconColor : Style->IconColor, Color))
	{
		return Color;
	}
	return GetTextColor(nullptr, bHighlighted);
}
