#pragma once

#include "CoreMinimal.h"
#include "MenuWidgetStyle.h"
#include "Framework/Text/TextLayout.h"
#include "MenuButtonStyle.generated.h"

/**
 * Apparence d'une famille de boutons de menu (UMenuButtonWidget) : celle de UMenuWidgetStyle, plus l'alignement
 * du texte, l'icône et la taille minimale. Un Data Asset par famille (DA_ButtonStyle_Primary, DA_ButtonStyle_Small…).
 * Équivalent CommonUI : UCommonButtonStyle.
 */
UCLASS(BlueprintType)
class PLAGUETALEGO_API UMenuButtonStyle : public UMenuWidgetStyle
{
	GENERATED_BODY()

public:
	UMenuButtonStyle();

	// Sans style ou token introuvable : même repli que le texte
	static FLinearColor GetIconColor(const UMenuButtonStyle* Style, bool bHighlighted);

	// --- Text ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Text", meta = (ToolTip = "Alignment of the label text."))
	TEnumAsByte<ETextJustify::Type> Justification = ETextJustify::Left;

	// --- Icon (WBP_MenuIconButton) ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icon", meta = (Categories = "UI.Color", ToolTip = "Icon tint when not highlighted."))
	FGameplayTag IconColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icon", meta = (Categories = "UI.Color", ToolTip = "Icon tint when highlighted (mouse over or keyboard selection)."))
	FGameplayTag HighlightedIconColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Icon", meta = (ClampMin = "0", ToolTip = "Displayed size of the icon. 0 = size set in the WBP."))
	FVector2D IconSize = FVector2D::ZeroVector;

	// --- Size ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Size", meta = (ClampMin = "0", ToolTip = "Minimum width of the button. 0 = fit the content. Needs a Size Box named SizeBox in the WBP."))
	float MinWidth = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Size", meta = (ClampMin = "0", ToolTip = "Minimum height of the button. 0 = fit the content. Needs a Size Box named SizeBox in the WBP."))
	float MinHeight = 0.f;
};
