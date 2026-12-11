#include "BoardTextBlock.h"
#include "BoardUIThemeSettings.h"

#define LOCTEXT_NAMESPACE "BoardTextBlock"

void UBoardTextBlock::SetTextStyle(FGameplayTag InTextStyle)
{
	TextStyle = InTextStyle;
	ApplyTheme();
}

void UBoardTextBlock::SetColorOverride(FGameplayTag InColorOverride)
{
	ColorOverride = InColorOverride;
	ApplyTheme();
}

// Appelé à la création du widget Slate et à chaque modification dans le Designer : le thème y est appliqué avant
// que Super ne pousse les propriétés vers le STextBlock
void UBoardTextBlock::SynchronizeProperties()
{
	ApplyTheme();
	Super::SynchronizeProperties();

#if WITH_EDITOR
	if (!ThemeChangedHandle.IsValid())
	{
		ThemeChangedHandle = UBoardUIThemeSettings::OnThemeChanged().AddUObject(this, &UBoardTextBlock::ApplyTheme);
	}
#endif
}

void UBoardTextBlock::BeginDestroy()
{
#if WITH_EDITOR
	UBoardUIThemeSettings::OnThemeChanged().Remove(ThemeChangedHandle);
#endif
	Super::BeginDestroy();
}

void UBoardTextBlock::ApplyTheme()
{
	FGameplayTag ColorToken = ColorOverride;
	if (const FBoardTextStyle* Style = UBoardUIThemeSettings::FindTextStyle(TextStyle))
	{
		FSlateFontInfo AppliedFont;
		if (UBoardUIThemeSettings::FindFont(TextStyle, AppliedFont))
		{
			SetFont(AppliedFont);
		}
		if (!ColorToken.IsValid())
		{
			ColorToken = Style->Color;
		}
	}
	FLinearColor Color;
	if (UBoardUIThemeSettings::FindColor(ColorToken, Color))
	{
		SetColorAndOpacity(FSlateColor(Color));
	}
}

#if WITH_EDITOR
const FText UBoardTextBlock::GetPaletteCategory()
{
	return LOCTEXT("PaletteCategory", "Board");
}
#endif

#undef LOCTEXT_NAMESPACE
