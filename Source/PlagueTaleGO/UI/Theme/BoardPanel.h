#pragma once

#include "CoreMinimal.h"
#include "Components/Border.h"
#include "BoardPanel.generated.h"

class UMenuPanelStyle;

/**
 * Panneau du thème (palette UMG > Board > Board Panel) : un Border dont le fond et les marges viennent d'un
 * Data Asset de style (UMenuPanelStyle). À utiliser pour tout fond de panneau ou de cadre à la place d'un Border.
 */
UCLASS(meta = (DisplayName = "Board Panel"))
class PLAGUETALEGO_API UBoardPanel : public UBorder
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Theme")
	void SetPanelStyle(UMenuPanelStyle* InStyle);

protected:
	virtual void SynchronizeProperties() override;
	virtual void BeginDestroy() override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Theme", meta = (ToolTip = "Look of the panel (background, tint, padding). Empty = brush and padding set on this widget."))
	TObjectPtr<UMenuPanelStyle> Style;

private:
	void ApplyTheme();

#if WITH_EDITOR
	FDelegateHandle ThemeChangedHandle;
#endif
};
