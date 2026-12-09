#pragma once

#include "CoreMinimal.h"
#include "BoardUIStyle.h"
#include "GameplayTagContainer.h"
#include "Layout/Margin.h"
#include "Styling/SlateBrush.h"
#include "MenuPanelStyle.generated.h"

/**
 * Apparence d'une famille de panneaux (UBoardPanel) : fond (9-slice, texture ou matériau), teinte, marges.
 * Un Data Asset par famille (DA_PanelStyle_Dialog, DA_PanelStyle_Tooltip…).
 */
UCLASS(BlueprintType)
class PLAGUETALEGO_API UMenuPanelStyle : public UBoardUIStyle
{
	GENERATED_BODY()

public:
	FSlateBrush GetBackground() const;

	// --- Background ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background", meta = (ToolTip = "Draw As = Box for a 9-slice texture (Margin = borders), Image for a texture or a material, None for no background."))
	FSlateBrush Background;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background", meta = (Categories = "UI.Color", ToolTip = "Palette color multiplied with the background. Empty = Tint of the brush."))
	FGameplayTag BackgroundTint;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background", meta = (Categories = "UI.Color", ToolTip = "Palette color of the outline (Draw As = Rounded Box, Outline Settings > Width > 0). Empty = outline color of the brush."))
	FGameplayTag BackgroundOutline;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background", meta = (ToolTip = "Space between the background edges and the content."))
	FMargin Padding = FMargin(24.f);
};
