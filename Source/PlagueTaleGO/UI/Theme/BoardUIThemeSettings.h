#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "BoardUIThemeTypes.h"
#include "BoardUIThemeSettings.generated.h"

/**
 * Tokens du thème de l'interface, affichés dans Project Settings > Game > Board UI Theme (Config/DefaultGame.ini) :
 * la palette (UI.Color.*) et les rôles de texte (UI.Text.*).
 * Les styles (UBoardUIStyle) et les widgets Board Text / Board Panel y font référence par tag : changer une valeur ici
 * met à jour toute l'interface. Fichier texte : deux personnes qui modifient deux tokens différents ne sont pas en conflit.
 * Équivalent Godot : les couleurs, polices et tailles d'une ressource Theme (sans propagation par l'arbre des nœuds).
 * Token vide ou inconnu : le widget garde la valeur réglée dans son WBP (warning [UITheme] une fois si inconnu).
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Board UI Theme"))
class PLAGUETALEGO_API UBoardUIThemeSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UBoardUIThemeSettings();

	static bool FindColor(const FGameplayTag& Token, FLinearColor& OutColor);
	static const FBoardTextStyle* FindTextStyle(const FGameplayTag& Token);
	static bool FindFont(const FGameplayTag& Token, FSlateFontInfo& OutFont);

	// Token vide ou inconnu : teinte / couleur du contour réglée dans le brush. Le contour n'existe qu'en Draw As = Rounded Box
	static FSlateBrush TintBrush(const FSlateBrush& Brush, const FGameplayTag& Tint, const FGameplayTag& OutlineColor = FGameplayTag());

#if WITH_EDITOR
	// Diffusé quand un token ou un style change : les widgets ouverts (Designer UMG, PIE) se remettent à jour
	static FSimpleMulticastDelegate& OnThemeChanged();

	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	UPROPERTY(Config, EditAnywhere, Category = "Theme|Palette", meta = (TitleProperty = "Token", ToolTip = "Named colors of the interface, chosen in the styles and the Board Text widgets."))
	TArray<FBoardThemeColor> Palette;

	UPROPERTY(Config, EditAnywhere, Category = "Theme|Typography", meta = (TitleProperty = "Token", ToolTip = "Text roles: font, size and default color of each category of texts."))
	TArray<FBoardTextStyle> TextStyles;

private:
	void WarnOnce(const FGameplayTag& Token, const TCHAR* Reason) const;

	mutable TSet<FGameplayTag> WarnedTokens;
};
