#pragma once

#include "CoreMinimal.h"
#include "MenuNavigableWidget.h"
#include "Styling/SlateBrush.h"
#include "MenuButtonWidget.generated.h"

class UButton;
class UImage;
class UMenuButtonStyle;
class UMenuButtonWidget;
class USizeBox;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMenuButtonEvent, UMenuButtonWidget*, Button);

/**
 * Bouton générique des menus : clic souris ou Entrée, texte et / ou icône, son de clic via UBoardAudioSubsystem.
 * Surlignage, disponibilité, sons de survol et de refus : UMenuNavigableWidget.
 * Non focusable : le clavier passe par Enhanced Input puis par l'écran parent (UMenuScreenWidget),
 * jamais par le focus Slate (qui se perd au moindre clic dans le monde).
 * WBP_MenuButton : [Size Box « SizeBox » optionnel] > Button « Button » (Is Focusable décoché) > TextBlock « Label ».
 * WBP_MenuIconButton : même classe, Image « Icon » à la place du texte.
 * L'apparence vient du Style (UMenuButtonStyle, Data Asset partagé) ; texte, icône et sons se règlent sur chaque instance.
 */
UCLASS(Abstract)
class PLAGUETALEGO_API UMenuButtonWidget : public UMenuNavigableWidget
{
	GENERATED_BODY()

public:
	UMenuButtonWidget(const FObjectInitializer& ObjectInitializer);

	// Clic souris ou Entrée sur le bouton surligné
	virtual void Press() override;

	UPROPERTY(BlueprintAssignable, Category = "UI")
	FOnMenuButtonEvent OnClicked;

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeOnInitialized() override;
	virtual void ApplyVisuals() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Button;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Label;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> Icon;

	// Taille minimale réglée par le style (MinWidth / MinHeight)
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<USizeBox> SizeBox;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI", meta = (ToolTip = "Text shown on the button."))
	FText LabelText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI", meta = (ToolTip = "Icon shown on the button (needs an Image named Icon in the WBP). Empty = image set in the WBP. Its tint comes from the style."))
	FSlateBrush IconBrush;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI", meta = (ToolTip = "Look of the button (font, colors, backgrounds, size). Empty = layout of the WBP, label and icon turn white when highlighted."))
	TObjectPtr<UMenuButtonStyle> Style;

	UPROPERTY(EditAnywhere, Category = "Audio", meta = (Categories = "Audio", ToolTip = "Played when the button is pressed. Empty = silent."))
	FGameplayTag ClickSound;

private:
	UFUNCTION()
	void HandleButtonClicked();

	UFUNCTION()
	void HandleButtonHovered();

	UFUNCTION()
	void HandleButtonUnhovered();
};
