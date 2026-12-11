#pragma once

#include "CoreMinimal.h"
#include "MenuNavigableWidget.h"
#include "Types/SlateEnums.h"
#include "MenuComboBoxWidget.generated.h"

class UBorder;
class UComboBoxString;
class UMenuComboBoxStyle;
class UMenuComboBoxWidget;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMenuComboBoxChanged, UMenuComboBoxWidget*, ComboBoxWidget, int32, NewIndex);

/**
 * Ligne « selectbox » des menus : « Libellé  [ 1920 x 1080  v ] », une valeur choisie dans une liste déroulante (ex. résolution).
 * Souris : la liste s'ouvre au clic. Clavier : l'écran parent transmet ← → (Adjust), la valeur change sans ouvrir la liste
 * (la liste déroulante utilise le focus Slate, que les menus n'utilisent pas). Pas de bouclage aux extrémités.
 * Ne connaît aucun réglage : le propriétaire remplit la liste (SetOptions) et réagit à OnSelectionChanged.
 * WBP_MenuComboBox : Border « Background » (Visible, reçoit le survol) > TextBlock « Label » (optionnel),
 * ComboBox (String) « ComboBox » (Is Focusable décoché). Indisponible : la liste ne s'ouvre plus.
 */
UCLASS(Abstract)
class PLAGUETALEGO_API UMenuComboBoxWidget : public UMenuNavigableWidget
{
	GENERATED_BODY()

public:
	UMenuComboBoxWidget(const FObjectInitializer& ObjectInitializer);

	virtual bool Adjust(int32 Step) override;

	void SetLabel(const FText& InLabel);

	// Sans déclencher OnSelectionChanged. Liste identique à l'actuelle : seule la sélection change
	void SetOptions(const TArray<FString>& InOptions, int32 InSelectedIndex);

	UFUNCTION(BlueprintPure, Category = "UI")
	int32 GetSelectedIndex() const;

	UPROPERTY(BlueprintAssignable, Category = "UI")
	FOnMenuComboBoxChanged OnSelectionChanged;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativePreConstruct() override;
	virtual void NativeOnInitialized() override;
	virtual void ApplyVisuals() override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UBorder> Background;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Label;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UComboBoxString> ComboBox;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI", meta = (ToolTip = "Text shown on the left of the select box."))
	FText LabelText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI", meta = (ToolTip = "Look of the row (text role and colors of the label, backgrounds of the Background border) and of the select box. Empty = layout of the WBP."))
	TObjectPtr<UMenuComboBoxStyle> Style;

	UPROPERTY(EditAnywhere, Category = "Audio", meta = (Categories = "Audio", ToolTip = "Played when the selection changes. Empty = silent."))
	FGameplayTag ChangeSound;

private:
	UFUNCTION()
	void HandleComboBoxSelectionChanged(FString SelectedItem, ESelectInfo::Type SelectionType);
};
