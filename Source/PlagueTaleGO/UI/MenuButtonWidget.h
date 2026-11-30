#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameplayTagContainer.h"
#include "MenuButtonWidget.generated.h"

class UButton;
class UMenuButtonStyle;
class UMenuButtonWidget;
class USizeBox;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMenuButtonEvent, UMenuButtonWidget*, Button);

/**
 * Bouton générique des menus : clic souris, surlignage (souris ou clavier), sons via UBoardAudioSubsystem.
 * Non focusable : le clavier passe par Enhanced Input puis par l'écran parent (UMainMenuScreenWidget),
 * jamais par le focus Slate (qui se perd au moindre clic dans le monde).
 * Mise en page dans WBP_MenuButton : [Size Box « SizeBox » optionnel] > Button « Button » (Is Focusable décoché) > TextBlock « Label ».
 * L'apparence vient du Style (UMenuButtonStyle, Data Asset partagé) ; le texte et les sons se règlent sur chaque instance.
 */
UCLASS(Abstract)
class PLAGUETALEGO_API UMenuButtonWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UMenuButtonWidget(const FObjectInitializer& ObjectInitializer);

	// Le son de survol n'est joué qu'au passage de non surligné à surligné
	void SetHighlighted(bool bInHighlighted, bool bPlaySound = true);

	UFUNCTION(BlueprintPure, Category = "UI")
	bool IsHighlighted() const { return bHighlighted; }

	// Indisponible : grisé, un clic joue le son de refus au lieu de valider
	UFUNCTION(BlueprintCallable, Category = "UI")
	void SetAvailable(bool bInAvailable);

	UFUNCTION(BlueprintPure, Category = "UI")
	bool IsAvailable() const { return bAvailable; }

	// Clic souris ou Entrée sur le bouton surligné
	void Press();

	// Vrai quand un écran (UMainMenuScreenWidget) gère le surlignage pour la navigation clavier.
	// Faux : le bouton se surligne seul au survol souris (ex. flèches du rail).
	void SetNavigationManaged(bool bInManaged);

	UPROPERTY(BlueprintAssignable, Category = "UI")
	FOnMenuButtonEvent OnClicked;

	UPROPERTY(BlueprintAssignable, Category = "UI")
	FOnMenuButtonEvent OnHovered;

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeOnInitialized() override;

	// Pour une animation propre au WBP (optionnel) : le style est déjà appliqué par le C++
	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void OnHighlightChanged(bool bIsHighlighted);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Button;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Label;

	// Taille minimale réglée par le style (MinWidth / MinHeight)
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<USizeBox> SizeBox;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI", meta = (ToolTip = "Text shown on the button."))
	FText LabelText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI", meta = (ToolTip = "Look of the button (font, colors, backgrounds, size). Empty = layout of the WBP, label turns white when highlighted."))
	TObjectPtr<UMenuButtonStyle> Style;

	UPROPERTY(EditAnywhere, Category = "Audio", meta = (Categories = "Audio", ToolTip = "Played when the button becomes highlighted. Empty = silent."))
	FGameplayTag HoverSound;

	UPROPERTY(EditAnywhere, Category = "Audio", meta = (Categories = "Audio", ToolTip = "Played when the button is pressed. Empty = silent."))
	FGameplayTag ClickSound;

	UPROPERTY(EditAnywhere, Category = "Audio", meta = (Categories = "Audio", ToolTip = "Played when an unavailable button is pressed. Empty = silent."))
	FGameplayTag DeniedSound;

private:
	UFUNCTION()
	void HandleButtonClicked();

	UFUNCTION()
	void HandleButtonHovered();

	UFUNCTION()
	void HandleButtonUnhovered();

	void ApplyVisuals();
	void PlaySound(const FGameplayTag& Event) const;

	bool bHighlighted = false;
	bool bAvailable = true;
	bool bNavigationManaged = false;
};
