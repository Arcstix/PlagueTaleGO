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
