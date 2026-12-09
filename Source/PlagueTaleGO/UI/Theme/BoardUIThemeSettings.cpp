#include "BoardUIThemeSettings.h"
#include "UIThemeTags.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "Engine/Font.h"

namespace
{
	const TCHAR* DefaultFontPath = TEXT("/Engine/EngineFonts/Roboto.Roboto");

	FBoardThemeColor MakeColor(const FGameplayTag& Token, const FLinearColor& Color)
	{
		FBoardThemeColor Entry;
		Entry.Token = Token;
		Entry.Color = Color;
		return Entry;
	}

	FBoardTextStyle MakeTextStyle(const FGameplayTag& Token, int32 Size, FName Typeface)
	{
		FBoardTextStyle Style;
		Style.Token = Token;
		Style.Font = TSoftObjectPtr<UFont>(FSoftObjectPath(DefaultFontPath));
		Style.Typeface = Typeface;
		Style.Size = Size;
		Style.Color = UIThemeTags::Color_Text;
		return Style;
	}
}

UBoardUIThemeSettings::UBoardUIThemeSettings()
{
	CategoryName = TEXT("Game");
	SectionName = TEXT("Board UI Theme");

	// Valeurs de départ (placeholder) : reprennent l'apparence d'avant le thème. DefaultGame.ini les remplace dès qu'on les modifie
	Palette.Add(MakeColor(UIThemeTags::Color_Text, FLinearColor(0.6f, 0.6f, 0.6f, 1.f)));
	Palette.Add(MakeColor(UIThemeTags::Color_TextHighlighted, FLinearColor::White));

	TextStyles.Add(MakeTextStyle(UIThemeTags::Text_Title, 64, FName("Bold")));
	TextStyles.Add(MakeTextStyle(UIThemeTags::Text_Heading, 40, FName("Bold")));
	TextStyles.Add(MakeTextStyle(UIThemeTags::Text_Body, 24, FName("Regular")));
	TextStyles.Add(MakeTextStyle(UIThemeTags::Text_Button, 32, FName("Bold")));
	TextStyles.Add(MakeTextStyle(UIThemeTags::Text_Caption, 18, FName("Regular")));
}

bool UBoardUIThemeSettings::FindColor(const FGameplayTag& Token, FLinearColor& OutColor)
{
	if (!Token.IsValid())
	{
		return false;
	}
	const UBoardUIThemeSettings* Settings = GetDefault<UBoardUIThemeSettings>();
	for (const FBoardThemeColor& Entry : Settings->Palette)
	{
		if (Entry.Token == Token)
		{
			OutColor = Entry.Color;
			return true;
		}
	}
	Settings->WarnOnce(Token, TEXT("couleur absente de la palette"));
	return false;
}

const FBoardTextStyle* UBoardUIThemeSettings::FindTextStyle(const FGameplayTag& Token)
{
	if (!Token.IsValid())
	{
		return nullptr;
	}
	const UBoardUIThemeSettings* Settings = GetDefault<UBoardUIThemeSettings>();
	for (const FBoardTextStyle& Style : Settings->TextStyles)
	{
		if (Style.Token == Token)
		{
			return &Style;
		}
	}
	Settings->WarnOnce(Token, TEXT("rôle de texte absent de Typography"));
	return nullptr;
}

bool UBoardUIThemeSettings::FindFont(const FGameplayTag& Token, FSlateFontInfo& OutFont)
{
	const FBoardTextStyle* Style = FindTextStyle(Token);
	if (!Style)
	{
		return false;
	}
	const UFont* Font = Style->Font.LoadSynchronous();
	if (!Font)
	{
		GetDefault<UBoardUIThemeSettings>()->WarnOnce(Token, TEXT("rôle de texte sans police"));
		return false;
	}
	OutFont = FSlateFontInfo(Font, Style->Size, Style->Typeface);
	OutFont.LetterSpacing = Style->LetterSpacing;
	return true;
}

FSlateBrush UBoardUIThemeSettings::TintBrush(const FSlateBrush& Brush, const FGameplayTag& Tint, const FGameplayTag& OutlineColor)
{
	FSlateBrush Result = Brush;
	FLinearColor Color;
	if (FindColor(Tint, Color))
	{
		Result.TintColor = FSlateColor(Color);
	}
	if (FindColor(OutlineColor, Color))
	{
		Result.OutlineSettings.Color = FSlateColor(Color);
	}
	return Result;
}

void UBoardUIThemeSettings::WarnOnce(const FGameplayTag& Token, const TCHAR* Reason) const
{
	bool bAlreadyWarned = false;
	WarnedTokens.Add(Token, &bAlreadyWarned);
	if (!bAlreadyWarned)
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[UITheme] %s : %s (Project Settings > Game > Board UI Theme). Valeur du WBP conservée."), *Token.ToString(), Reason);
	}
}

#if WITH_EDITOR
FSimpleMulticastDelegate& UBoardUIThemeSettings::OnThemeChanged()
{
	static FSimpleMulticastDelegate Delegate;
	return Delegate;
}

void UBoardUIThemeSettings::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	WarnedTokens.Reset();
	OnThemeChanged().Broadcast();
}
#endif
