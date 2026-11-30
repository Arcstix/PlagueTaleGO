#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "MainMenuPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class UMainMenuScreenWidget;
struct FInputActionValue;

/**
 * Entrées du menu principal (Enhanced Input). Ne contient aucune logique de menu :
 * - Navigate / Confirm / Back vont d'abord à l'écran affiché (AMainMenuHUD), qui les traduit en demandes ;
 * - sans écran pour les traiter, Back est envoyé directement à UMainMenuSubsystem.
 * La caméra est choisie par UMainMenuSubsystem : le controller ne la gère pas (bAutoManageActiveCameraTarget = false).
 */
UCLASS()
class PLAGUETALEGO_API AMainMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AMainMenuPlayerController();

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (ToolTip = "Mapping context of the main menu (IMC_Menu)."))
	TObjectPtr<UInputMappingContext> MenuMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (ToolTip = "Axis2D: arrows / ZQSD / WASD. X = right, Y = up."))
	TObjectPtr<UInputAction> NavigateAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (ToolTip = "Enter / Space: press the highlighted button."))
	TObjectPtr<UInputAction> ConfirmAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (ToolTip = "Escape / Backspace: previous screen."))
	TObjectPtr<UInputAction> BackAction;

private:
	void HandleNavigate(const FInputActionValue& Value);
	void HandleConfirm();
	void HandleBack();

	UMainMenuScreenWidget* GetActiveScreen() const;
};
