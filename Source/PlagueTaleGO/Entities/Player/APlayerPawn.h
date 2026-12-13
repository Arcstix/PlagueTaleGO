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

	// --- Feedback « aspiré par la Créature » (visuel uniquement, 13/12/2026, demande GP) ---

	// Le pion penche vers Source (la Créature qui aspire), tremble et se redresse par à-coups, comme s'il résistait.
	// Seule la rotation de l'acteur change (visuel) : la case occupée ne change pas. Strength (0 à 1) dose l'angle
	// (1 = AspirationLeanAngle) ; rappeler avec une autre force la fait glisser vers elle, une autre source change la direction
	void StartAspirationLean(const AActor* Source, float Strength = 1.f);

	// Le pion se redresse en douceur. Sans effet si une autre source a pris la main entre-temps
	void StopAspirationLean(const AActor* Source);

	// --- Feedback « défaite » (visuel uniquement, 13/12/2026, demande GP : comme Hitman GO) ---

	// Le pion bascule et tombe à plat dans la direction PushDirection (horizontale : celle de la Créature qui l'attrape),
	// en pivotant sur le bord de sa base, avec un petit rebond. Coupe l'inclinaison et le va-et-vient ; ensuite plus
	// aucun feedback ne le bouge. La relance du niveau reste gérée par UDefeatState
	void PlayDefeatFall(const FVector& PushDirection);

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

	// Inclinaison maximale vers la Créature pendant l'aspiration (degrés). 0 = pas d'inclinaison
	UPROPERTY(EditDefaultsOnly, Category = "Board|Feedback", meta = (ClampMin = "0", ClampMax = "45", Units = "Degrees",
		ToolTip = "Maximum lean toward the creature while it sucks the player in. 0 = no lean."))
	float AspirationLeanAngle = 12.f;

	// Temps pour pencher au début de l'aspiration, et pour se redresser à la fin
	UPROPERTY(EditDefaultsOnly, Category = "Board|Feedback", meta = (ClampMin = "0.01", Units = "Seconds",
		ToolTip = "Time to reach the full lean when the aspiration starts."))
	float AspirationLeanBlendInTime = 0.25f;

	UPROPERTY(EditDefaultsOnly, Category = "Board|Feedback", meta = (ClampMin = "0.01", Units = "Seconds",
		ToolTip = "Time to stand straight again when the aspiration ends."))
	float AspirationLeanBlendOutTime = 0.5f;

	// À-coups de résistance : toutes les ResistInterval secondes, il se redresse vite de ResistAmount (part de
	// l'inclinaison) pendant ResistShare du cycle, puis se fait reprendre
	UPROPERTY(EditDefaultsOnly, Category = "Board|Feedback", meta = (ClampMin = "0.1", Units = "Seconds",
		ToolTip = "Time between two resisting jerks (the pawn quickly straightens up, then gets pulled again)."))
	float AspirationLeanResistInterval = 0.7f;

	UPROPERTY(EditDefaultsOnly, Category = "Board|Feedback", meta = (ClampMin = "0", ClampMax = "1",
		ToolTip = "How much of the lean is lost during a resisting jerk (0 = no jerk, 1 = fully straight)."))
	float AspirationLeanResistAmount = 0.6f;

	UPROPERTY(EditDefaultsOnly, Category = "Board|Feedback", meta = (ClampMin = "0.05", ClampMax = "1",
		ToolTip = "Share of each cycle taken by the resisting jerk (shorter = sharper)."))
	float AspirationLeanResistShare = 0.25f;

	// Tremblement de l'inclinaison (part de l'angle) et sa vitesse
	UPROPERTY(EditDefaultsOnly, Category = "Board|Feedback", meta = (ClampMin = "0", ClampMax = "1",
		ToolTip = "Trembling of the lean, as a share of the lean angle."))
	float AspirationLeanTrembleAmount = 0.2f;

	UPROPERTY(EditDefaultsOnly, Category = "Board|Feedback", meta = (ClampMin = "0",
		ToolTip = "Speed of the lean trembling."))
	float AspirationLeanTrembleFrequency = 9.f;

	// Chute de défaite : angle final (90 = à plat), durée de la bascule (accélère comme une pièce qui tombe), rebond
	UPROPERTY(EditDefaultsOnly, Category = "Board|Feedback", meta = (ClampMin = "0", ClampMax = "120", Units = "Degrees",
		ToolTip = "Defeat fall: final tilt of the pawn (90 = lying flat). 0 = no fall."))
	float DefeatFallAngle = 90.f;

	UPROPERTY(EditDefaultsOnly, Category = "Board|Feedback", meta = (ClampMin = "0.05", Units = "Seconds",
		ToolTip = "Defeat fall: time to tip over (it accelerates like a falling game piece)."))
	float DefeatFallDuration = 0.45f;

	UPROPERTY(EditDefaultsOnly, Category = "Board|Feedback", meta = (ClampMin = "0", Units = "Seconds",
		ToolTip = "Defeat fall: delay before tipping over (the creature arrives first)."))
	float DefeatFallDelay = 0.1f;

	UPROPERTY(EditDefaultsOnly, Category = "Board|Feedback", meta = (ClampMin = "0", ClampMax = "30", Units = "Degrees",
		ToolTip = "Defeat fall: small bounce when the pawn hits the ground (degrees back up). 0 = no bounce."))
	float DefeatFallBounceAngle = 8.f;

	UPROPERTY(EditDefaultsOnly, Category = "Board|Feedback", meta = (ClampMin = "0.01", Units = "Seconds",
		ToolTip = "Defeat fall: duration of the bounce."))
	float DefeatFallBounceDuration = 0.25f;

	// Distance (cm) entre le pivot du pion (ses pieds) et le bord de sa base sur lequel il bascule
	UPROPERTY(EditDefaultsOnly, Category = "Board|Feedback", meta = (ClampMin = "0", Units = "Centimeters",
		ToolTip = "Defeat fall: distance from the pawn's pivot (its feet) to the edge of its base it tips over on."))
	float DefeatFallPivotOffset = 15.f;

	// Créé en C++ : tous les BP enfants l'ont, sans risque de l'oublier
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BlueDust")
	TObjectPtr<UBlueDustTrailComponent> BlueDustTrail;

private:
	// Va-et-vient en cours : position de repos, direction (horizontale) et temps écoulé
	bool bRefusedShaking = false;
	FVector RefusedShakeBase = FVector::ZeroVector;
	FVector RefusedShakeDirection = FVector::ZeroVector;
	float RefusedShakeElapsed = 0.f;

	// Un pas du va-et-vient (appelé par Tick)
	void TickRefusedShake(float DeltaSeconds);

	// Inclinaison d'aspiration en cours : rotation de repos, source, direction (horizontale), force (0 à 1), temps
	void TickAspirationLean(float DeltaSeconds);
	bool bLeaning = false;       // vrai tant que l'inclinaison n'est pas revenue à 0
	float LeanTarget = 0.f;      // force demandée (0 = il se redresse) ; LeanEnvelope glisse vers elle
	FRotator LeanBaseRotation = FRotator::ZeroRotator;
	TWeakObjectPtr<const AActor> LeanSource;
	FVector LeanDirection = FVector::ForwardVector;
	float LeanEnvelope = 0.f;
	float LeanElapsed = 0.f;

	// Chute de défaite : position et rotation debout, direction, temps écoulé (délai compris). bFallen reste vrai
	// après la chute : plus aucun feedback ne touche le pion
	void TickDefeatFall(float DeltaSeconds);
	bool bFalling = false;
	bool bFallen = false;
	FVector FallBaseLocation = FVector::ZeroVector;
	FRotator FallBaseRotation = FRotator::ZeroRotator;
	FVector FallDirection = FVector::ForwardVector;
	float FallElapsed = 0.f;
};