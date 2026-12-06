#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Text/TextLayout.h"
#include "Layout/Margin.h"
#include "Styling/SlateBrush.h"
#include "MenuButtonStyle.generated.h"

/**
 * Apparence partagée des boutons de menu (UMenuButtonWidget) et des lignes d'option (UMenuOptionWidget) :
 * police, couleurs du texte et de l'icône, fonds, marges, taille minimale.
 * Un Data Asset par famille de boutons (DA_ButtonStyle_Primary, DA_ButtonStyle_Small…) : le modifier met à jour
 * tous les boutons qui l'utilisent. Équivalent CommonUI : UCommonButtonStyle.
 * Fond « surligné » = survol souris ET sélection clavier (le clavier n'utilise pas l'état Hovered de Slate).
 */
UCLASS(BlueprintType)
class PLAGUETALEGO_API UMenuButtonStyle : public UDataAsset
{
	GENERATED_BODY()

public:
	UMenuButtonStyle();

	// Valeurs de repli quand aucun style n'est choisi (Style vide sur l'instance)
	static FLinearColor GetTextColor(const UMenuButtonStyle* Style, bool bHighlighted);
	static FLinearColor GetIconColor(const UMenuButtonStyle* Style, bool bHighlighted);
	static float GetOpacity(const UMenuButtonStyle* Style, bool bAvailable);

	// --- Texte ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Text", meta = (ToolTip = "Font family, typeface, size, outline and letter spacing of the label."))
	FSlateFontInfo Font;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Text", meta = (ToolTip = "Label color when the button is not highlighted."))
	FLinearColor NormalTextColor = FLinearColor(0.6f, 0.6f, 0.6f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Text", meta = (ToolTip = "Label color when the button is highlighted (mouse over or keyboard selection)."))
	FLinearColor HighlightedTextColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Text", meta = (ToolTip = "Alignment of the label text."))
	TEnumAsByte<ETextJustify::Type> Justification = ETextJustify::Left;

	// --- Icône (WBP_MenuIconButton) ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icon", meta = (ToolTip = "Icon tint when the button is not highlighted."))
	FLinearColor NormalIconColor = FLinearColor(0.6f, 0.6f, 0.6f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icon", meta = (ToolTip = "Icon tint when the button is highlighted (mouse over or keyboard selection)."))
	FLinearColor HighlightedIconColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icon", meta = (ClampMin = "0", ToolTip = "Displayed size of the icon. 0 = size set in the WBP."))
	FVector2D IconSize = FVector2D::ZeroVector;

	// --- Fond (Draw As = None : bouton texte seul) ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background", meta = (ToolTip = "Background when not highlighted. Draw As = None for a text-only button; Tint = background color."))
	FSlateBrush NormalBackground;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background", meta = (ToolTip = "Background when highlighted (mouse over or keyboard selection)."))
	FSlateBrush HighlightedBackground;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background", meta = (ToolTip = "Background while the mouse button is held down."))
	FSlateBrush PressedBackground;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background", meta = (ToolTip = "Space between the background edges and the label."))
	FMargin Padding = FMargin(12.f, 6.f);

	// --- Taille et état ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Size", meta = (ClampMin = "0", ToolTip = "Minimum width of the button. 0 = fit the label. Needs a Size Box named SizeBox in WBP_MenuButton."))
	float MinWidth = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Size", meta = (ClampMin = "0", ToolTip = "Minimum height of the button. 0 = fit the label. Needs a Size Box named SizeBox in WBP_MenuButton."))
	float MinHeight = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Size", meta = (ClampMin = "0", ClampMax = "1", ToolTip = "Opacity of the button when it is unavailable."))
	float UnavailableOpacity = 0.4f;
};
