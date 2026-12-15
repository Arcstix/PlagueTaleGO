#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameplayTagContainer.h"
#include "MenuNavigableWidget.generated.h"

class UMenuNavigableWidget;
class UWidgetAnimation;

// État affiché dans le Designer UMG uniquement, pour régler le thème sans lancer le jeu
UENUM()
enum class EMenuPreviewState : uint8
{
	Normal,
	Highlighted,
	Unavailable
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMenuNavigableEvent, UMenuNavigableWidget*, Widget);

/**
 * Base de tout élément qu'un écran de menu (UMenuScreenWidget) parcourt au clavier : bouton, ligne d'option…
 * Surlignage commun à la souris et au clavier (jamais de focus Slate), disponibilité, sons de survol et de refus.
 * Le survol d'un enfant Visible (bouton, Border de fond, slider…) remonte jusqu'au widget : tout l'élément réagit.
 * Les sous-classes appliquent leur apparence dans ApplyVisuals et réagissent à Press (Entrée) et Adjust (← →).
 * Animations optionnelles du WBP (onglet Animations, noms exacts) : HighlightAnim, jouée en avant au surlignage et en arrière
 * à sa sortie ; PressAnim, jouée à la validation ou au changement de valeur. Elles animent transforms, opacité et paramètres
 * de matériau ; les couleurs restent celles du style (une piste de couleur serait écrasée).
 */
UCLASS(Abstract)
class PLAGUETALEGO_API UMenuNavigableWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UMenuNavigableWidget(const FObjectInitializer& ObjectInitializer);

	// Le son de survol n'est joué qu'au passage de non surligné à surligné
	void SetHighlighted(bool bInHighlighted, bool bPlaySound = true);

	UFUNCTION(BlueprintPure, Category = "UI")
	bool IsHighlighted() const { return bHighlighted; }

	// Indisponible : grisé, une action joue le son de refus au lieu de s'exécuter
	UFUNCTION(BlueprintCallable, Category = "UI")
	void SetAvailable(bool bInAvailable);

	UFUNCTION(BlueprintPure, Category = "UI")
	bool IsAvailable() const { return bAvailable; }

	// Entrée sur l'élément surligné
	virtual void Press() {}

	// Axe perpendiculaire à la navigation de l'écran (← → sur un écran vertical). Vrai si l'entrée est traitée
	virtual bool Adjust(int32 Step) { return false; }

	// Vrai quand un écran gère le surlignage (navigation clavier). Faux : l'élément se surligne seul au survol
	void SetNavigationManaged(bool bInManaged);

	// Identifiant libre pour le propriétaire (ex. canal de volume d'une ligne générée)
	// Élément intégré à un autre (ex. flèches d'une ligne d'option) : c'est le propriétaire qui joue les sons
	virtual void ClearSounds();

	FName GetOptionId() const { return OptionId; }
	void SetOptionId(FName InOptionId) { OptionId = InOptionId; }

	UPROPERTY(BlueprintAssignable, Category = "UI")
	FOnMenuNavigableEvent OnHovered;

protected:
	virtual void NativePreConstruct() override;
	virtual void BeginDestroy() override;
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;

	virtual void ApplyVisuals() {}

	void PlaySound(const FGameplayTag& Event) const;

	void PlayPressAnimation();

	// Réaction propre au WBP en plus de HighlightAnim (optionnel) : l'apparence est déjà appliquée par le C++
	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void OnHighlightChanged(bool bIsHighlighted);

	UPROPERTY(EditAnywhere, Category = "Audio", meta = (Categories = "Audio", ToolTip = "Played when the widget becomes highlighted. Empty = silent."))
	FGameplayTag HoverSound;

	UPROPERTY(EditAnywhere, Category = "Audio", meta = (Categories = "Audio", ToolTip = "Played when the widget is used while unavailable. Empty = silent."))
	FGameplayTag DeniedSound;

	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> HighlightAnim;

	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> PressAnim;

#if WITH_EDITORONLY_DATA
	UPROPERTY(EditAnywhere, Category = "UI|Preview", meta = (ToolTip = "State shown in the UMG Designer only, to tune the theme without playing. No effect in game."))
	EMenuPreviewState DesignPreviewState = EMenuPreviewState::Normal;
#endif

private:
#if WITH_EDITOR
	void HandleThemeChanged();

	FDelegateHandle ThemeChangedHandle;
#endif

	bool bHighlighted = false;
	bool bAvailable = true;
	bool bNavigationManaged = false;
	FName OptionId;
};
