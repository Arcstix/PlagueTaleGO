// PlayerPawn.h
#pragma once

#include "CoreMinimal.h"
#include "PlagueTaleGO/Entities/ABoardPawn.h"
#include "PlagueTaleGO/Board/BoardTypes.h"
#include "APlayerPawn.generated.h"

class ABoardNode;
class UBlueDustTrailComponent;

/**
 * Pion du joueur. Sert à identifier le joueur (Cast<APlayerPawn>) et porte ce qui lui est propre :
 * la trace de poussière bleue (UBlueDustTrailComponent), réglable dans BP_PlayerPawn en sélectionnant le composant.
 */
UCLASS()
class PLAGUETALEGO_API APlayerPawn : public ABoardPawn
{
	GENERATED_BODY()

public:
	APlayerPawn();

	// Applique les réglages du niveau (UPlayerPlacementSettings), avant BeginPlay. Sans réglages : valeurs du BP.
	virtual void ApplyPlacementSettings(const UBoardPlacementSettings* Settings) override;

	// Le joueur peut entrer sur la tête d'une Créature active : il y meurt (défaite décidée par le conducteur)
	virtual bool CanEnterCellOf(const ABoardPawn* Occupant) const override;

	// Trace de poussière bleue laissée derrière le joueur (point d'accès des futures features : ver, statue…)
	UFUNCTION(BlueprintPure, Category = "BlueDust")
	UBlueDustTrailComponent* GetBlueDustTrail() const { return BlueDustTrail; }

	// --- Feedback « déplacement refusé » (visuel uniquement) ---

	// Le pion fait un petit va-et-vient vers TowardLocation (là où le joueur voulait aller), puis revient en place.
	// Sans effet pendant un déplacement
	void PlayRefusedShake(const FVector& TowardLocation);

	// Coupe le va-et-vient et remet le pion exactement en place (à appeler avant tout déplacement)
	void StopRefusedShake();

protected:
	virtual void Tick(float DeltaSeconds) override;

	// Amplitude du va-et-vient (cm) quand le joueur clique vers une case où il ne peut pas aller
	UPROPERTY(EditDefaultsOnly, Category = "Board|Feedback", meta = (ClampMin = "0", Units = "Centimeters",
		ToolTip = "Amplitude of the back-and-forth shake when the player clicks toward a cell they cannot move to. 0 = no shake."))
	float RefusedShakeAmplitude = 8.f;

	// Durée du va-et-vient
	UPROPERTY(EditDefaultsOnly, Category = "Board|Feedback", meta = (ClampMin = "0.05", Units = "Seconds",
		ToolTip = "Duration of the refused-move shake."))
	float RefusedShakeDuration = 0.3f;

	// Vitesse du va-et-vient (allers-retours par seconde)
	UPROPERTY(EditDefaultsOnly, Category = "Board|Feedback", meta = (ClampMin = "0.5",
		ToolTip = "Speed of the refused-move shake, in back-and-forths per second."))
	float RefusedShakeFrequency = 10.f;

	// Créé en C++ : tous les BP enfants l'ont, sans risque de l'oublier
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BlueDust")
	TObjectPtr<UBlueDustTrailComponent> BlueDustTrail;

private:
	// Va-et-vient en cours : position de repos, direction (horizontale) et temps écoulé
	bool bRefusedShaking = false;
	FVector RefusedShakeBase = FVector::ZeroVector;
	FVector RefusedShakeDirection = FVector::ZeroVector;
	float RefusedShakeElapsed = 0.f;
};