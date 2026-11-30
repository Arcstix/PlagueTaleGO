#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MainMenuScreenWidget.generated.h"

class UMainMenuSubsystem;
class UMenuButtonWidget;

UENUM(BlueprintType)
enum class EMenuNavigationAxis : uint8
{
	Vertical,
	Horizontal
};

/**
 * Base d'un écran du menu principal (un widget par écran, affiché par AMainMenuHUD).
 * Navigation clavier sans focus Slate : une liste ordonnée de boutons et un index surligné ;
 * Confirm presse le bouton surligné. Le survol souris déplace le surlignage : clavier et souris restent cohérents.
 * Les sous-classes déclarent leurs boutons (BindWidget) et appellent SetNavigableButtons dans NativeOnInitialized.
 */
UCLASS(Abstract)
class PLAGUETALEGO_API UMainMenuScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// Appelé par le HUD à chaque apparition de l'écran : remet le surlignage, puis les sous-classes rafraîchissent leurs données
	virtual void OnScreenShown();

	// Appelé par le HUD juste après OnScreenShown : déclenche l'événement Blueprint OnShown
	void NotifyShown();

	// Les fonctions Handle* renvoient vrai si l'entrée a été traitée
	virtual bool HandleNavigate(FIntPoint Direction);
	virtual bool HandleConfirm();
	virtual bool HandleBack();

protected:
	// Ordre de la liste = ordre de navigation (haut → bas, ou gauche → droite)
	void SetNavigableButtons(const TArray<UMenuButtonWidget*>& InButtons);

	UMainMenuSubsystem* GetMenu() const;

	// Numéro de niveau affiché, sur 2 chiffres minimum (1 → « 01 », 12 → « 12 »)
	static FText FormatLevelNumber(int32 LevelNumber);

	// À chaque apparition de l'écran, une fois les données à jour : animation d'apparition du WBP (optionnel)
	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void OnShown();

	UPROPERTY(EditAnywhere, Category = "UI", meta = (ToolTip = "Keyboard axis used to move between the buttons of this screen."))
	EMenuNavigationAxis NavigationAxis = EMenuNavigationAxis::Vertical;

	UPROPERTY(EditAnywhere, Category = "UI", meta = (ClampMin = "0", ToolTip = "Button highlighted when the screen appears (index in navigation order)."))
	int32 DefaultButtonIndex = 0;

private:
	UFUNCTION()
	void HandleButtonHovered(UMenuButtonWidget* Button);

	void HighlightIndex(int32 NewIndex, bool bPlaySound);
	bool IsNavigable(int32 Index) const;

	UPROPERTY()
	TArray<TObjectPtr<UMenuButtonWidget>> NavigableButtons;

	int32 HighlightedIndex = INDEX_NONE;
};
