// BoardPlayerController.h
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "BoardPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class ABoardNode;
class ABoardCameraRig;
struct FInputActionValue;
class ABoardPawn;

/**
 * Transforme les entrées du joueur en intentions pour UGameFlowSubsystem.
 * Ne contient AUCUNE logique de tour : il ne sait pas dans quel état est la partie.
 * Pause : PauseAction est transmise à ABoardHUD ; pendant la pause, IMC_Menu est ajouté et ses actions vont à l'écran
 * affiché par le HUD (comme dans le menu principal). En pause, ni survol des cases ni glisser de la caméra.
 */
UCLASS()
class PLAGUETALEGO_API ABoardPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	// Rig de caméra du niveau (nullptr si la vue est un simple CameraActor)
	ABoardCameraRig* GetCameraRig() const { return CameraRig; }

	// Appelé par ABoardHUD à l'ouverture / la fermeture du menu pause : ajoute ou retire MenuMappingContext
	void SetMenuInputEnabled(bool bEnabled);
	
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;
	
	UPROPERTY(EditDefaultsOnly, Category = "MappingContext")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	// Clic gauche / toucher : choisir une case
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> SelectAction;

	// Molette : changer de point de vue
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> CameraViewAction;

	// Échap / P : ouvre et ferme le menu pause (« Trigger when Paused » coché sur l'action pour fermer avec P)
	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (ToolTip = "Escape / P: opens and closes the pause menu. Check Trigger when Paused on the action."))
	TObjectPtr<UInputAction> PauseAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (ToolTip = "Mapping context added while the pause menu is open (IMC_Menu)."))
	TObjectPtr<UInputMappingContext> MenuMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (ToolTip = "Axis2D (IA_MenuNavigate). Trigger when Paused must be checked."))
	TObjectPtr<UInputAction> MenuNavigateAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (ToolTip = "IA_MenuConfirm. Trigger when Paused must be checked."))
	TObjectPtr<UInputAction> MenuConfirmAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (ToolTip = "IA_MenuBack. Trigger when Paused must be checked."))
	TObjectPtr<UInputAction> MenuBackAction;

	// Tag de la caméra du plateau à placer dans le niveau
	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	FName BoardCameraTag = TEXT("BoardCamera");

private:
	// Clic gauche : case jouable → intention, sinon → glisser caméra
	void HandleSelectStarted();
	void HandleSelectCompleted();

	// Le pion joueur est créé par le GameMode après le BeginPlay du controller : on s'y abonne dès qu'il existe
	void TryBindPlayerPawn();

	UFUNCTION()   // obligatoire pour AddDynamic
	void HandlePlayerMoveFinished(ABoardPawn* MovedPawn);

	TWeakObjectPtr<ABoardPawn> BoundPlayerPawn;

	bool bCameraDragging = false;

	// Distance max (pixels) entre l'appui et le relâchement pour qu'un clic sur une case non jouable soit un clic refusé, pas un glisser
	UPROPERTY(EditDefaultsOnly, Category = "Audio", meta = (ClampMin = "0", ToolTip = "Max cursor distance (pixels) between press and release for a click on a non-playable cell to play the denied sound instead of being a camera drag."))
	float DeniedClickMaxDistance = 8.f;

	// Case non jouable appuyée pendant que le joueur peut agir (candidate au son « clic refusé »)
	TWeakObjectPtr<ABoardNode> PressedNode;
	FVector2D PressCursorPosition = FVector2D::ZeroVector;

	void TryPlayDeniedClickSound();

	// Position du curseur à l'image précédente, pour calculer le mouvement du glisser
	FVector2D LastCursorPosition = FVector2D::ZeroVector;

	// Faux tant qu'aucune position de curseur n'a été lue depuis le début du glisser
	bool bHasLastCursorPosition = false;

	// Envoie au rig le mouvement du curseur depuis l'image précédente
	void UpdateCameraDrag();
	
	void SetupBoardCamera();

	// Vérifie la case sous le curseur et prévient le conducteur si elle a changé
	void UpdateHover();

	// Dernière case signalée (faible : le controller ne garde pas la case en vie)
	TWeakObjectPtr<ABoardNode> HoveredNode;

	ABoardNode* GetNodeUnderCursor() const;

	UPROPERTY()
	TObjectPtr<ABoardCameraRig> CameraRig;

	void HandleCameraView(const FInputActionValue& Value);

	void HandlePause();
	void HandleMenuNavigate(const FInputActionValue& Value);
	void HandleMenuConfirm();
	void HandleMenuBack();
};
