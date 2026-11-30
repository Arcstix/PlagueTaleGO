#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "MainMenuPlayerController.generated.h"

class AMenuLevelNode;
class UInputAction;
class UInputMappingContext;
class UMainMenuScreenWidget;
struct FInputActionValue;

/**
 * Entrées du menu principal (Enhanced Input). Ne contient aucune logique de menu :
 * - Navigate / Confirm / Back vont d'abord à l'écran affiché (AMainMenuHUD), qui les traduit en demandes ;
 * - sans écran pour les traiter, Back est envoyé directement à UMainMenuSubsystem ;
 * - molette, clic / glisser et survol des zones de niveau vont directement à UMainMenuSubsystem (monde 3D).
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

	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (ToolTip = "Axis1D: mouse wheel. One notch = one level on the rail."))
	TObjectPtr<UInputAction> ScrollAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (ToolTip = "Left mouse button: click a level zone, or hold and drag to move along the rail."))
	TObjectPtr<UInputAction> PointerAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (ClampMin = "0", ToolTip = "Mouse travel (pixels) after which a click becomes a drag of the rail."))
	float DragThreshold = 8.f;

	virtual void PlayerTick(float DeltaTime) override;

private:
	void HandleNavigate(const FInputActionValue& Value);
	void HandleConfirm();
	void HandleBack();
	void HandleScroll(const FInputActionValue& Value);
	void HandlePointerPressed();
	void HandlePointerReleased();

	void UpdatePointerDrag();
	void UpdateHover();

	UMainMenuScreenWidget* GetActiveScreen() const;

	// Zone de niveau sous la souris (seul le ClickVolume de chaque zone est testé, pas le décor)
	AMenuLevelNode* GetLevelNodeUnderCursor() const;

	TWeakObjectPtr<AMenuLevelNode> PressedNode;
	FVector2D PressPosition = FVector2D::ZeroVector;
	FVector2D LastDragPosition = FVector2D::ZeroVector;
	bool bPointerDown = false;
	bool bDragging = false;
};
