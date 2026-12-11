#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MenuScreenWidget.generated.h"

class UMenuNavigableWidget;
class UMenuScreenWidget;
class UWidgetAnimation;
struct FWidgetAnimationState;

UENUM(BlueprintType)
enum class EMenuNavigationAxis : uint8
{
	Vertical,
	Horizontal
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMenuScreenBackRequested, UMenuScreenWidget*, Screen);

/**
 * Base d'un écran de menu (menu principal, paramètres, pause). Navigation clavier sans focus Slate :
 * une liste ordonnée d'éléments (UMenuNavigableWidget) et un index surligné ; Confirm presse l'élément surligné,
 * l'axe perpendiculaire le règle (Adjust). Le survol souris déplace le surlignage : clavier et souris restent cohérents.
 * L'écran ne sait pas qui l'affiche : son bouton Retour / Fermer diffuse OnBackRequested, le HUD qui l'affiche décide.
 * Les sous-classes déclarent leurs éléments (BindWidget) et appellent SetNavigableButtons dans NativeOnInitialized.
 * Le HUD l'affiche et le cache par ShowScreen / HideScreen. Animation optionnelle du WBP nommée ShowAnim : jouée en avant à
 * l'apparition, à l'envers à la fermeture ; l'écran n'est caché (Collapsed) qu'à sa fin. Sans ShowAnim : apparition et
 * disparition immédiates.
 */
UCLASS(Abstract)
class PLAGUETALEGO_API UMenuScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// Visible, données à jour (OnScreenShown), événement OnShown, puis ShowAnim. Annule une fermeture en cours
	void ShowScreen(ESlateVisibility InVisibility = ESlateVisibility::SelfHitTestInvisible);

	// Animé : plus de clics, ShowAnim à l'envers puis Collapsed. Immédiat : avant un fondu au noir (UMG est dessiné par-dessus)
	void HideScreen(bool bImmediate = false);

	// Remet le surlignage, puis les sous-classes rafraîchissent leurs données (appelé par ShowScreen)
	virtual void OnScreenShown();

	// Les fonctions Handle* renvoient vrai si l'entrée a été traitée
	virtual bool HandleNavigate(FIntPoint Direction);
	virtual bool HandleConfirm();
	virtual bool HandleBack();

	UPROPERTY(BlueprintAssignable, Category = "UI")
	FOnMenuScreenBackRequested OnBackRequested;

protected:
	virtual void NativeOnInitialized() override;

	// Ordre de la liste = ordre de navigation (haut → bas, ou gauche → droite)
	void SetNavigableButtons(const TArray<UMenuNavigableWidget*>& InButtons);

	// Bouton Retour / Fermer de l'écran
	void RequestBack();

	// Numéro de niveau affiché, sur 2 chiffres minimum (1 → « 01 », 12 → « 12 »)
	static FText FormatLevelNumber(int32 LevelNumber);

	// À chaque apparition de l'écran, une fois les données à jour, juste avant ShowAnim (optionnel)
	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void OnShown();

	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> ShowAnim;

	UPROPERTY(EditAnywhere, Category = "UI", meta = (ToolTip = "Keyboard axis used to move between the buttons of this screen. The other axis adjusts the highlighted option."))
	EMenuNavigationAxis NavigationAxis = EMenuNavigationAxis::Vertical;

	UPROPERTY(EditAnywhere, Category = "UI", meta = (ClampMin = "0", ToolTip = "Button highlighted when the screen appears (index in navigation order)."))
	int32 DefaultButtonIndex = 0;

private:
	UFUNCTION()
	void HandleButtonHovered(UMenuNavigableWidget* Button);

	void HandleAnimationFinished(FWidgetAnimationState& State);

	void HighlightIndex(int32 NewIndex, bool bPlaySound);
	bool IsNavigable(int32 Index) const;

	UPROPERTY()
	TArray<TObjectPtr<UMenuNavigableWidget>> NavigableButtons;

	int32 HighlightedIndex = INDEX_NONE;
	bool bHiding = false;
};
