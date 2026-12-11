#pragma once

#include "CoreMinimal.h"
#include "MenuNavigableWidget.h"
#include "MenuOptionWidget.generated.h"

class UBorder;
class UMenuButtonWidget;
class UMenuWidgetStyle;
class UMenuOptionWidget;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMenuOptionChanged, UMenuOptionWidget*, Option, int32, NewIndex);

/**
 * Ligne d'option des menus : « Libellé  ◀ Valeur ▶ », une valeur choisie dans une courte liste (ex. mode d'affichage).
 * Clavier : l'écran parent transmet ← → (Adjust). Souris : flèches cliquables. Pas de bouclage aux extrémités.
 * Ne connaît aucun réglage : le propriétaire remplit la liste (SetValues) et réagit à OnValueChanged.
 * WBP_MenuOption : Border « Background » (Visible, reçoit le survol) > TextBlock « Label » (optionnel),
 * WBP_MenuIconButton « PreviousButton », TextBlock « Value », WBP_MenuIconButton « NextButton » (icône et style sur l'instance).
 * Les flèches sont rendues muettes : la ligne joue elle-même les sons de changement et de refus.
 */
UCLASS(Abstract)
class PLAGUETALEGO_API UMenuOptionWidget : public UMenuNavigableWidget
{
	GENERATED_BODY()

public:
	UMenuOptionWidget(const FObjectInitializer& ObjectInitializer);

	virtual bool Adjust(int32 Step) override;

	void SetLabel(const FText& InLabel);

	// Sans déclencher OnValueChanged
	void SetValues(const TArray<FText>& InValues, int32 InSelectedIndex);

	// Sans déclencher OnValueChanged
	void SetSelectedIndex(int32 InIndex);

	UFUNCTION(BlueprintPure, Category = "UI")
	int32 GetSelectedIndex() const { return SelectedIndex; }

	UPROPERTY(BlueprintAssignable, Category = "UI")
	FOnMenuOptionChanged OnValueChanged;

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeOnInitialized() override;
	virtual void ApplyVisuals() override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UBorder> Background;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Label;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Value;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> PreviousButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> NextButton;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI", meta = (ToolTip = "Text shown on the left of the option."))
	FText LabelText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI", meta = (ToolTip = "Look of the row: text role and colors of the texts, backgrounds of the Background border. Empty = layout of the WBP."))
	TObjectPtr<UMenuWidgetStyle> Style;

	UPROPERTY(EditAnywhere, Category = "Audio", meta = (Categories = "Audio", ToolTip = "Played when the value changes. Empty = silent."))
	FGameplayTag ChangeSound;

private:
	UFUNCTION()
	void HandlePreviousClicked(UMenuButtonWidget* Button);

	UFUNCTION()
	void HandleNextClicked(UMenuButtonWidget* Button);

	void RefreshValue();

	TArray<FText> Values;
	int32 SelectedIndex = INDEX_NONE;
};
