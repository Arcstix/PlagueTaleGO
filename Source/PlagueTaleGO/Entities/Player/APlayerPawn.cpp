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
	if (IsMoving() || RefusedShakeAmplitude <= 0.f || bFallen)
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

	TickRefusedShake(DeltaSeconds);
	TickAspirationLean(DeltaSeconds);
	TickDefeatFall(DeltaSeconds);

	// ABoardPawn coupe le Tick à la fin d'un déplacement : on le garde tant qu'un effet visuel est en cours
	SetActorTickEnabled(IsMoving() || bRefusedShaking || bLeaning || bFalling);
}

void APlayerPawn::PlayDefeatFall(const FVector& PushDirection)
{
	if (bFalling || bFallen || DefeatFallAngle <= 0.f)
	{
		return;
	}
	// Position et rotation debout : sans le va-et-vient ni l'inclinaison d'aspiration en cours
	StopRefusedShake();
	FallBaseRotation = bLeaning ? LeanBaseRotation : GetActorRotation();
	bLeaning = false;
	LeanTarget = 0.f;
	SetActorRotation(FallBaseRotation);
	FallBaseLocation = GetActorLocation();

	FallDirection = PushDirection.GetSafeNormal2D();
	if (FallDirection.IsNearlyZero())
	{
		FallDirection = -GetActorForwardVector().GetSafeNormal2D();   // à défaut : en arrière
	}
	FallElapsed = 0.f;
	bFalling = true;
	bFallen = true;
	SetActorTickEnabled(true);
}

void APlayerPawn::TickDefeatFall(float DeltaSeconds)
{
	if (!bFalling)
	{
		return;
	}
	FallElapsed += DeltaSeconds;
	const float Time = FallElapsed - DefeatFallDelay;
	if (Time < 0.f)
	{
		return;   // la Créature arrive d'abord
	}

	// Bascule : angle en t² (accélère comme une pièce qui tombe), puis petit rebond amorti (demi-sinus) en touchant le sol
	const float Duration = FMath::Max(DefeatFallDuration, 0.05f);
	float Angle = DefeatFallAngle;
	if (Time < Duration)
	{
		Angle = DefeatFallAngle * FMath::Square(Time / Duration);
	}
	else
	{
		const float Bounce = (Time - Duration) / FMath::Max(DefeatFallBounceDuration, 0.01f);
		if (Bounce >= 1.f)
		{
			bFalling = false;   // à plat, définitivement (bFallen reste vrai)
		}
		else
		{
			Angle -= DefeatFallBounceAngle * FMath::Sin(PI * Bounce) * (1.f - Bounce);
		}
	}

	// Rotation autour du bord de la base côté chute (comme l'inclinaison d'aspiration : le haut part vers FallDirection).
	// Pivot hors du centre : la position bouge aussi (rotation de l'acteur autour de ce point)
	const FVector Axis = FVector::CrossProduct(FVector::UpVector, FallDirection).GetSafeNormal();
	const FQuat Fall(Axis, FMath::DegreesToRadians(Angle));
	const FVector Pivot = FallBaseLocation + FallDirection * DefeatFallPivotOffset;
	SetActorLocationAndRotation(Pivot + Fall.RotateVector(FallBaseLocation - Pivot), Fall * FallBaseRotation.Quaternion());
}

void APlayerPawn::StartAspirationLean(const AActor* Source, float Strength)
{
	Strength = FMath::Clamp(Strength, 0.f, 1.f);
	if (!Source || AspirationLeanAngle <= 0.f || Strength <= 0.f || bFallen)   // tombé : plus d'inclinaison
	{
		return;
	}
	// Déjà penché : seule la source change. Sinon, la rotation actuelle devient la rotation de repos
	if (!bLeaning)
	{
		LeanBaseRotation = GetActorRotation();
		LeanEnvelope = 0.f;
		LeanElapsed = 0.f;
	}
	LeanSource = Source;
	bLeaning = true;
	LeanTarget = Strength;
	SetActorTickEnabled(true);
}

void APlayerPawn::StopAspirationLean(const AActor* Source)
{
	// Une autre Créature a pris la main : c'est elle qui l'arrêtera
	if (LeanSource.IsValid() && LeanSource.Get() != Source)
	{
		return;
	}
	LeanTarget = 0.f;   // le Tick le redresse, puis remet exactement la rotation de repos
}

void APlayerPawn::TickAspirationLean(float DeltaSeconds)
{
	if (!bLeaning)
	{
		return;
	}
	LeanElapsed += DeltaSeconds;

	// Force : glisse vers la force demandée (BlendIn pour monter, BlendOut pour descendre, temps pour un écart de 1)
	const float BlendTime = (LeanTarget > LeanEnvelope) ? AspirationLeanBlendInTime : AspirationLeanBlendOutTime;
	LeanEnvelope = FMath::FInterpConstantTo(LeanEnvelope, LeanTarget, DeltaSeconds, 1.f / FMath::Max(BlendTime, 0.01f));
	if (LeanTarget <= 0.f && LeanEnvelope <= 0.f)
	{
		bLeaning = false;
		SetActorRotation(LeanBaseRotation);   // exactement comme avant
		return;
	}

	// Direction horizontale vers la Créature, suivie à chaque image (gardée si elle disparaît)
	if (LeanSource.IsValid())
	{
		const FVector Direction = (LeanSource->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		if (!Direction.IsNearlyZero())
		{
			LeanDirection = Direction;
		}
	}

	// Angle : tiré vers la Créature, avec un tremblement (bruit de Perlin) et des à-coups de résistance
	// (redressement rapide en demi-sinus au début de chaque cycle, puis il se fait reprendre)
	const float Tremble = 1.f + AspirationLeanTrembleAmount * FMath::PerlinNoise1D(LeanElapsed * AspirationLeanTrembleFrequency);
	const float Interval = FMath::Max(AspirationLeanResistInterval, 0.1f);
	const float Phase = FMath::Fmod(LeanElapsed, Interval) / Interval;
	const float Share = FMath::Clamp(AspirationLeanResistShare, 0.05f, 1.f);
	const float Resist = (Phase < Share) ? FMath::Sin(PI * Phase / Share) : 0.f;
	const float Angle = LeanEnvelope * AspirationLeanAngle * Tremble * (1.f - AspirationLeanResistAmount * Resist);

	// Rotation autour de l'axe horizontal perpendiculaire à la direction : le haut du pion part vers la Créature
	// (le pivot du pion est à ses pieds, posé sur la case)
	const FVector Axis = FVector::CrossProduct(FVector::UpVector, LeanDirection).GetSafeNormal();
	const FQuat Lean(Axis, FMath::DegreesToRadians(Angle));
	SetActorRotation(Lean * LeanBaseRotation.Quaternion());
}

void APlayerPawn::TickRefusedShake(float DeltaSeconds)
{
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


