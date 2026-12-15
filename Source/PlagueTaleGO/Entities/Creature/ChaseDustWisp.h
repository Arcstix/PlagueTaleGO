#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ChaseDustWisp.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;
class UCreatureEntityType;

/**
 * Mouvement d'une traînée le long de son chemin (les traînées du joueur et celles des traces au sol diffèrent).
 * Avancée = Travel × t^Acceleration sur FlightTime : Acceleration 1 = vitesse constante, 2 et plus = aspiration.
 */
struct FChaseDustWispMotion
{
	float FlightTime = 1.f;     // durée pour parcourir Travel (si Speed > 0 : calculée à partir de Speed)
	float Speed = 0.f;          // cm/s ; > 0 = vitesse constante, remplace FlightTime
	float Acceleration = 1.f;   // exposant de l'avancée (1 = constante)
	float MaxDistance = 0.f;    // distance parcourue avant de s'effacer ; 0 = jusqu'à la tête
	float Width = 0.f;          // largeur de la boîte d'apparition ; 0 = Chase Player Dust Width du Data Asset
	float Density = 1.f;        // DustDensity envoyée au Niagara
	float Size = 1.f;           // DustSize envoyée au Niagara
};

/**
 * Une petite traînée de poussière bleue aspirée vers la tête de la Créature pendant la poursuite
 * (demande GP, 12/12/2026). Pur affichage, créé par ACreaturePawn::PlayChasePlayerDustBurst, se détruit seul.
 *
 * Utilise le Niagara de la TRACE (NS_BlueDust) avec le même contrat que ABlueDustVisual : un segment
 * (SegmentStart → SegmentEnd) dont les particules apparaissent dans une boîte et meurent hors d'un masque.
 * Ici le segment VOYAGE le long d'un CHEMIN DE CASES (comme l'aspiration de la détection, qui part des cases) :
 * de son point de départ (corps du joueur, ou une trace au sol) de case en case vers la tête, selon FChaseDustWispMotion
 * (vitesse constante pour le joueur, accélération = aspiration pour les traces). La queue suit à Length derrière.
 * Les particules (espace monde) naissent à l'avant et meurent à l'arrière : la poussière semble filer le long des liens.
 * Fin du trajet (tête, ou MaxDistance) : la queue rejoint l'avant, puis fondu.
 * Équivalent Unity : un GameObject temporaire avec un ParticleSystem en World Space qu'on déplace dans Update.
 */
UCLASS(NotBlueprintable, NotPlaceable)
class PLAGUETALEGO_API AChaseDustWisp : public AActor
{
	GENERATED_BODY()

public:
	AChaseDustWisp();

	/**
	 * Démarre la traînée.
	 * Points : chemin à suivre (monde), du départ jusqu'à la case de la tête ; le dernier point est remplacé
	 * à chaque frame par la tête de Creature (elle bouge pendant ses pas). Au moins 2 points.
	 * Motion : mouvement propre à chaque traînée (celles du joueur et celles des traces au sol diffèrent).
	 */
	void Launch(UNiagaraSystem* System, const UCreatureEntityType* Settings, const TArray<FVector>& Points,
		AActor* Creature, const FChaseDustWispMotion& InMotion);

	// Arrête tout de suite : plus de nouvelles particules, fondu, destruction (fin de la poursuite)
	void Dissipate();

protected:
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category = "Creature")
	TObjectPtr<UNiagaraComponent> Effect;

private:
	// Point du chemin à la distance D (cm depuis le départ), avec l'ondulation sur le côté
	FVector GetPathPoint(float D) const;

	// Recalcule les longueurs cumulées (le dernier point bouge avec la tête)
	void UpdateLengths();

	// Envoie le segment Tail → Head et l'opacité au Niagara (paramètres User de NS_BlueDust)
	void PushParameters(const FVector& Tail, const FVector& Head);

	void StartFade();

	TWeakObjectPtr<AActor> CreatureActor;

	TArray<FVector> PathPoints;
	TArray<float> CumulativeLengths;   // CumulativeLengths[i] = distance du départ au point i
	float TotalLength = 0.f;
	float TargetHeight = 0.f;

	// Ondulation sur le côté (cm), nulle aux deux bouts ; phase tirée au hasard pour que les traînées diffèrent
	float Wobble = 0.f;
	float WobblePhase = 0.f;

	FChaseDustWispMotion Motion;
	float Length = 100.f;
	float Width = 30.f;
	float FadeTime = 0.3f;

	float Elapsed = 0.f;
	float FadeElapsed = 0.f;
	float Alpha = 1.f;
	bool bFading = false;

	// Dernier segment envoyé (gardé pendant le fondu)
	FVector LastTail = FVector::ZeroVector;
	FVector LastHead = FVector::ZeroVector;
};
