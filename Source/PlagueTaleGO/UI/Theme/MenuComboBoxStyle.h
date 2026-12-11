#pragma once

#include "CoreMinimal.h"
#include "MenuWidgetStyle.h"
#include "Styling/SlateTypes.h"
#include "MenuComboBoxStyle.generated.h"

class UComboBoxString;

/**
 * Apparence des lignes selectbox (UMenuComboBoxWidget) : celle de UMenuWidgetStyle (libellé, fond de la ligne),
 * plus la selectbox elle-même (bouton, flèche, fond de la liste) et les entrées de la liste.
 * La police et la couleur de la valeur ne sont lues qu'à la construction de la selectbox (limite de UComboBoxString) :
 * après un changement, rouvrir le WBP ou relancer la PIE.
 */
UCLASS(BlueprintType)
class PLAGUETALEGO_API UMenuComboBoxStyle : public UMenuWidgetStyle
{
	GENERATED_BODY()

public:
	// À appeler avant la construction du widget Slate de la selectbox
	void ApplyConstructionProperties(UComboBoxString* ComboBox) const;

	void ApplyToComboBox(UComboBoxString* ComboBox) const;

#if WITH_EDITOR
	// Point de départ pour un nouveau style : celui d'une ComboBox (String) UMG neuve
	UFUNCTION(CallInEditor, Category = "Select Box")
	void ResetComboBoxStylesToEngineDefault();
#endif

	// --- Select Box ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Select Box", meta = (Categories = "UI.Text", ToolTip = "Text role of the selected value and of the list entries. Empty = text role of the label (Text Style)."))
	FGameplayTag ValueTextStyle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Select Box", meta = (Categories = "UI.Color", ToolTip = "Color of the selected value. Empty = color set in the WBP."))
	FGameplayTag ValueTextColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Select Box", meta = (InlineEditConditionToggle))
	bool bOverrideComboBoxStyle = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Select Box", meta = (EditCondition = "bOverrideComboBoxStyle", ToolTip = "Button, down arrow and list background (Combo Button Style > Menu Border Brush). Unchecked = style set in the WBP."))
	FComboBoxStyle ComboBoxStyle;

	// --- List ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "List", meta = (InlineEditConditionToggle))
	bool bOverrideItemStyle = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "List", meta = (EditCondition = "bOverrideItemStyle", ToolTip = "Backgrounds of the list entries (even / odd rows, hovered, selected). Unchecked = style set in the WBP."))
	FTableRowStyle ItemStyle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "List", meta = (Categories = "UI.Color", ToolTip = "Text color of the list entries. Empty = Text Color of the item style."))
	FGameplayTag ListTextColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "List", meta = (Categories = "UI.Color", ToolTip = "Text color of the selected list entry. Empty = Selected Text Color of the item style."))
	FGameplayTag ListSelectedTextColor;
};
