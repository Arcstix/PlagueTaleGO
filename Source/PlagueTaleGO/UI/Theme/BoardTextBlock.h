#pragma once

#include "CoreMinimal.h"
#include "Components/TextBlock.h"
#include "GameplayTagContainer.h"
#include "BoardTextBlock.generated.h"

/**
 * Texte du thème (palette UMG > Board > Board Text) : un TextBlock dont la police, la taille et la couleur viennent
 * d'un rôle de texte (UI.Text.*, Project Settings > Board UI Theme). À utiliser pour tout texte fixe d'un écran
 * (titre, nom de niveau, statut…) à la place d'un TextBlock : plus aucune police réglée à la main dans les WBP.
 * Un BindWidget de type UTextBlock accepte un Board Text : le remplacer dans un WBP ne demande aucun code.
 */
UCLASS(meta = (DisplayName = "Board Text"))
class PLAGUETALEGO_API UBoardTextBlock : public UTextBlock
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Theme")
	void SetTextStyle(FGameplayTag InTextStyle);

	UFUNCTION(BlueprintCallable, Category = "Theme")
	void SetColorOverride(FGameplayTag InColorOverride);

protected:
	virtual void SynchronizeProperties() override;
	virtual void BeginDestroy() override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme", meta = (Categories = "UI.Text", ToolTip = "Text role (font, size, default color) from Project Settings > Board UI Theme. Empty = font and color set on this widget."))
	FGameplayTag TextStyle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme", meta = (Categories = "UI.Color", ToolTip = "Palette color replacing the color of the text role. Empty = color of the text role."))
	FGameplayTag ColorOverride;

private:
	void ApplyTheme();

#if WITH_EDITOR
	FDelegateHandle ThemeChangedHandle;
#endif
};
