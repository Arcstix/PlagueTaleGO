#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MenuLevelRail.generated.h"

class UCameraComponent;
class USceneComponent;
class USplineComponent;

/**
 * Rail de la sélection des niveaux : une spline (le fil des niveaux) et une caméra qui glisse dessus.
 * Le rail ne décide jamais où aller : UMainMenuSubsystem lui donne une distance cible (aimantation sur un niveau)
 * ou un glissement (souris). Il la rejoint en douceur ; le Tick n'est actif que pendant le mouvement.
 * La caméra est un enfant de CameraMount : son décalage et son angle se règlent dans le viewport du BP.
 */
UCLASS()
class PLAGUETALEGO_API AMenuLevelRail : public AActor
{
	GENERATED_BODY()

public:
	AMenuLevelRail();

	virtual void Tick(float DeltaTime) override;

	// Distance le long de la spline du point le plus proche de WorldLocation
	float GetDistanceOfLocation(const FVector& WorldLocation) const;

	float GetCurrentDistance() const { return CurrentDistance; }
	bool IsMoving() const { return IsActorTickEnabled(); }

	// Rejoint Distance en douceur (ou immédiatement), bornée à [Min, Max]
	void MoveTo(float Distance, bool bInstant = false);

	// Suit la souris sans lissage ; ScreenDelta en pixels (vers le bas = positif)
	void DragBy(float ScreenDelta);

	// Bornes du déplacement : premier et dernier niveau (le glissement peut les dépasser de Overscroll)
	void SetBounds(float InMinDistance, float InMaxDistance);

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USplineComponent> Spline;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneComponent> CameraMount;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(EditAnywhere, Category = "Menu|Rail", meta = (ClampMin = "0",
		ToolTip = "How fast the camera reaches the level it snaps to. 0 = instant."))
	float SnapSpeed = 8.f;

	UPROPERTY(EditAnywhere, Category = "Menu|Rail", meta = (ClampMin = "0",
		ToolTip = "Rail distance (cm) travelled per pixel of mouse drag."))
	float DragSpeed = 4.f;

	UPROPERTY(EditAnywhere, Category = "Menu|Rail", meta = (ToolTip = "Unchecked: dragging the mouse down moves the camera forward along the rail, as if grabbing the scene."))
	bool bInvertDrag = false;

	UPROPERTY(EditAnywhere, Category = "Menu|Rail", meta = (ClampMin = "0", Units = "Centimeters",
		ToolTip = "How far a mouse drag can go past the first and last level before snapping back."))
	float Overscroll = 200.f;

	UPROPERTY(EditAnywhere, Category = "Menu|Rail", meta = (ClampMin = "0", Units = "Centimeters",
		ToolTip = "Editor preview only: camera position along the rail."))
	float PreviewDistance = 0.f;

private:
	void ApplyDistance(float Distance);

	float CurrentDistance = 0.f;
	float TargetDistance = 0.f;
	float MinDistance = 0.f;
	float MaxDistance = TNumericLimits<float>::Max();
};
