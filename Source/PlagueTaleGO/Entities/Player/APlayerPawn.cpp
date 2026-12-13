// PlayerPawn.cpp
#include "APlayerPawn.h"
#include "PlagueTaleGO/Board/BoardSubsystem.h"
#include "PlagueTaleGO/BlueDust/BlueDustTrailComponent.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlayerPlacementSettings.h"
#include "Engine/World.h"
#include "PlagueTaleGO/Entities/Creature/CreaturePawn.h"

APlayerPawn::APlayerPawn()
{
	// Composant « par défaut » (CreateDefaultSubobject) : existe dans la classe et dans tous ses BP enfants
	BlueDustTrail = CreateDefaultSubobject<UBlueDustTrailComponent>(TEXT("BlueDustTrail"));
}

void APlayerPawn::ApplyPlacementSettings(const UBoardPlacementSettings* Settings)
{
	Super::ApplyPlacementSettings(Settings);

	// Pas de réglages : DA_Entity_Player sans Settings Class, ou placement soumis avant son ajout
	// (il les reçoit à sa prochaine édition dans le Board Editor). Les valeurs du BP s'appliquent.
	const UPlayerPlacementSettings* PlayerSettings = Cast<UPlayerPlacementSettings>(Settings);
	if (!PlayerSettings || !BlueDustTrail)
	{
		return;
	}

	if (PlayerSettings->bOverrideTrailLength)
	{
		BlueDustTrail->SetTrailLength(PlayerSettings->TrailLength);
		UE_LOG(LogPlagueTaleGO, Log, TEXT("[BlueDust] Durée de la trace remplacée par le niveau : %d"), PlayerSettings->TrailLength);
	}
}

void APlayerPawn::PlayRefusedShake(const FVector& TowardLocation)
{
	if (IsMoving() || RefusedShakeAmplitude <= 0.f)
	{
		return;
	}
	// Un nouveau refus pendant un va-et-vient repart de la vraie position de repos, pas de la position décalée
	if (!bRefusedShaking)
	{
		RefusedShakeBase = GetActorLocation();
	}

	// Direction horizontale vers la case visée : le pion « essaie » d'y aller puis est repoussé
	RefusedShakeDirection = (TowardLocation - RefusedShakeBase).GetSafeNormal2D();
	if (RefusedShakeDirection.IsNearlyZero())
	{
		RefusedShakeDirection = GetActorRightVector();   // même case : simple « non » de côté
	}
	RefusedShakeElapsed = 0.f;
	bRefusedShaking = true;
	SetActorTickEnabled(true);
}

void APlayerPawn::StopRefusedShake()
{
	if (!bRefusedShaking)
	{
		return;
	}
	bRefusedShaking = false;
	SetActorLocation(RefusedShakeBase);
}

void APlayerPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);   // déplacement de case (ABoardPawn), s'il y en a un

	if (!bRefusedShaking)
	{
		return;
	}
	if (IsMoving())
	{
		bRefusedShaking = false;   // filet de sécurité : le déplacement a la priorité
		return;
	}

	RefusedShakeElapsed += DeltaSeconds;
	const float Duration = FMath::Max(RefusedShakeDuration, KINDA_SMALL_NUMBER);
	if (RefusedShakeElapsed >= Duration)
	{
		StopRefusedShake();
		SetActorTickEnabled(false);   // ABoardPawn ne garde le Tick que pendant un déplacement
		return;
	}

	// Sinus amorti : 1er élan vers la case refusée, puis allers-retours de plus en plus petits.
	// Seul l'acteur bouge (visuel) : la case occupée sur le plateau ne change pas
	const float Progress = RefusedShakeElapsed / Duration;
	const float Wave = FMath::Sin(2.f * PI * RefusedShakeFrequency * RefusedShakeElapsed);
	const float Offset = RefusedShakeAmplitude * Wave * FMath::Square(1.f - Progress);
	SetActorLocation(RefusedShakeBase + RefusedShakeDirection * Offset);
}

bool APlayerPawn::CanEnterCellOf(const ABoardPawn* Occupant) const
{
	// Seule la tête occupe une case : le corps est bloqué (IsNodeBlocked) et refusé avant ce test
	const ACreaturePawn* Creature = Cast<ACreaturePawn>(Occupant);
	return Creature && Creature->IsActive();
}


