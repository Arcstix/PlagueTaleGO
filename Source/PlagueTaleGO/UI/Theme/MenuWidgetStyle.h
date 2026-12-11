#pragma once

#include "CoreMinimal.h"
#include "BoardUIStyle.h"
#include "GameplayTagContainer.h"
#include "Layout/Margin.h"
#include "Styling/SlateBrush.h"
#include "MenuWidgetStyle.generated.h"

class UBorder;
class UTextBlock;

/**
 * Apparence commune des éléments de menu (UMenuNavigableWidget) : rôle et couleurs du texte, fonds, marges, opacité
 * quand indisponible. Utilisé tel quel par les lignes d'option (UMenuOptionWidget) ; boutons, sliders et selectbox
 * ont leur sous-classe. Fond « surligné » = survol souris ET sélection clavier.
 */
UCLASS(BlueprintType)
class PLAGUETALEGO_API UMenuWidgetStyle : public UBoardUIStyle
{
	GENERATED_BODY()

public:
	UMenuWidgetStyle();

	// Sans style ou token introuvable : gris, blanc quand surligné
	static FLinearColor GetTextColor(const UMenuWidgetStyle* Style, bool bHighlighted);
	static float GetOpacity(const UMenuWidgetStyle* Style, bool bAvailable);

	// Couleur toujours appliquée ; police seulement si le rôle de texte est trouvé
	static void ApplyToText(const UMenuWidgetStyle* Style, UTextBlock* Text, bool bHighlighted);

	// Sans style, le Border garde son réglage du WBP
	static void ApplyToBackground(const UMenuWidgetStyle* Style, UBorder* Background, bool bHighlighted);

	FSlateBrush GetBackground(bool bHighlighted) const;
	FSlateBrush GetPressedBackground() const;

	// --- Text ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Text", meta = (Categories = "UI.Text", ToolTip = "Text role of the texts (font, size). Empty = font set in the WBP."))
	FGameplayTag TextStyle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Text", meta = (Categories = "UI.Color", ToolTip = "Text color when not highlighted."))
	FGameplayTag TextColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Text", meta = (Categories = "UI.Color", ToolTip = "Text color when highlighted (mouse over or keyboard selection)."))
	FGameplayTag HighlightedTextColor;

	// --- Background (Draw As = None : pas de fond) ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background", meta = (ToolTip = "Background when not highlighted. Draw As = Box for a 9-slice texture (Margin = borders), Image for a texture or a material, None for no background."))
	FSlateBrush NormalBackground;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background", meta = (Categories = "UI.Color", ToolTip = "Palette color multiplied with the normal background. Empty = Tint of the brush."))
	FGameplayTag NormalBackgroundTint;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background", meta = (Categories = "UI.Color", ToolTip = "Palette color of the outline of the normal background (Draw As = Rounded Box, Outline Settings > Width > 0). Empty = outline color of the brush."))
	FGameplayTag NormalBackgroundOutline;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background", meta = (ToolTip = "Background when highlighted (mouse over or keyboard selection)."))
	FSlateBrush HighlightedBackground;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background", meta = (Categories = "UI.Color", ToolTip = "Palette color multiplied with the highlighted background. Empty = Tint of the brush."))
	FGameplayTag HighlightedBackgroundTint;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background", meta = (Categories = "UI.Color", ToolTip = "Palette color of the outline of the highlighted background (Draw As = Rounded Box). Empty = outline color of the brush."))
	FGameplayTag HighlightedBackgroundOutline;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background", meta = (ToolTip = "Background while the mouse button is held down (buttons only)."))
	FSlateBrush PressedBackground;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background", meta = (Categories = "UI.Color", ToolTip = "Palette color multiplied with the pressed background. Empty = Tint of the brush."))
	FGameplayTag PressedBackgroundTint;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background", meta = (Categories = "UI.Color", ToolTip = "Palette color of the outline of the pressed background (Draw As = Rounded Box). Empty = outline color of the brush."))
	FGameplayTag PressedBackgroundOutline;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background", meta = (ToolTip = "Space between the background edges and the content."))
	FMargin Padding = FMargin(12.f, 6.f);

	// --- State ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "State", meta = (ClampMin = "0", ClampMax = "1", ToolTip = "Opacity of the widget when it is unavailable."))
	float UnavailableOpacity = 0.4f;
};
