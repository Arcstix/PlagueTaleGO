#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "BoardUIThemeTypes.generated.h"

class UFont;

// Couleur nommée de la palette
USTRUCT(BlueprintType)
struct FBoardThemeColor
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme", meta = (Categories = "UI.Color", ToolTip = "Name of the color, chosen in the styles and the Board Text widgets."))
	FGameplayTag Token;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme", meta = (ToolTip = "Value of the color."))
	FLinearColor Color = FLinearColor::White;
};

// Rôle de texte : police, taille et couleur par défaut d'une catégorie de textes (titre, texte courant, bouton…)
USTRUCT(BlueprintType)
struct FBoardTextStyle
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme", meta = (Categories = "UI.Text", ToolTip = "Name of the text role, chosen in the styles and the Board Text widgets."))
	FGameplayTag Token;

	// Référence soft (un chemin) : obligatoire pour une propriété Config, la police est chargée à la première utilisation
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme", meta = (ToolTip = "Font asset (the Font, not the Font Face)."))
	TSoftObjectPtr<UFont> Font;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme", meta = (ToolTip = "Typeface of the Font asset (Regular, Bold...), as named in the Font asset. Empty = first typeface."))
	FName Typeface;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme", meta = (ClampMin = "1", ToolTip = "Font size, in the same unit as UMG and image editors (Font DPI = 72)."))
	int32 Size = 24;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme", meta = (ToolTip = "Extra space between letters, in 1/1000 em."))
	int32 LetterSpacing = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme", meta = (Categories = "UI.Color", ToolTip = "Color of the Board Text widgets using this role. Empty = color set on the widget. Menu widgets use the colors of their style instead."))
	FGameplayTag Color;
};
