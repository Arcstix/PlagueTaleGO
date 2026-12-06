#pragma once

#include "CoreMinimal.h"
#include "MenuNavigableWidget.h"
#include "MenuOptionWidget.generated.h"

class UBorder;
class UButton;
class UMenuButtonStyle;
class UMenuOptionWidget;
class UProgressBar;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMenuOptionChanged, UMenuOptionWidget*, Option, int32, NewIndex);

/**
 * Ligne d'option des menus : « Libellé  ◀ Valeur ▶ », une valeur choisie dans une liste (mode d'affichage, résolution, volume…).
 * Clavier : l'écran parent transmet ← → (Adjust). Souris : flèches cliquables. Pas de bouclage aux extrémités.
 * Ne connaît aucun réglage : le propriétaire remplit la liste (SetValues) et réagit à OnValueChanged.
 * WBP_MenuOption : Border « Background » (Visible, reçoit le survol) > TextBlock « Label » (optionnel),
 * Button « PreviousButton », TextBlock « Value », ProgressBar « ValueBar » (optionnel), Button « NextButton ».
 * Les deux Button : Is Focusable décoché.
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

	// Barre de remplissage (volumes) : position de la valeur dans la liste
	void SetValueBarVisible(bool bVisible);

	// Identifiant libre pour le propriétaire (ex. canal de volume d'une ligne générée)
	FName GetOptionId() const { return OptionId; }
	void SetOptionId(FName InOptionId) { OptionId = InOptionId; }

	UPROPERTY(BlueprintAssignable, Category = "UI")
	FOnMenuOptionChanged OnValueChanged;

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeOnInitialized() override;
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;
	virtual void ApplyVisuals() override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UBorder> Background;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Label;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Value;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> PreviousButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> NextButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> ValueBar;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI", meta = (ToolTip = "Text shown on the left of the option."))
	FText LabelText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI", meta = (ToolTip = "Look of the row: font and colors of the texts, backgrounds of the Background border. Empty = layout of the WBP."))
	TObjectPtr<UMenuButtonStyle> Style;

	UPROPERTY(EditAnywhere, Category = "Audio", meta = (Categories = "Audio", ToolTip = "Played when the value changes. Empty = silent."))
	FGameplayTag ChangeSound;

private:
	UFUNCTION()
	void HandlePreviousClicked();

	UFUNCTION()
	void HandleNextClicked();

	void RefreshValue();

	TArray<FText> Values;
	int32 SelectedIndex = INDEX_NONE;
	FName OptionId;
};
