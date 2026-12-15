#include "ChaseDustWisp.h"

#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Level/Definitions/CreatureEntityType.h"

namespace ChaseDustWisp
{
	// Paramètres User de NS_BlueDust (contrat : BlueDust/CLAUDE.md § 7). Noms sans « User. »
	static const FName SegmentStart(TEXT("SegmentStart"));
	static const FName SegmentEnd(TEXT("SegmentEnd"));
	static const FName SegmentBoxSize(TEXT("SegmentBoxSize"));
	static const FName SegmentMaskSize(TEXT("SegmentMaskSize"));
	static const FName SegmentLength(TEXT("SegmentLength"));
	static const FName TrailAlpha(TEXT("TrailAlpha"));
	static const FName DustDensity(TEXT("DustDensity"));
	static const FName DustSize(TEXT("DustSize"));
	static const FName DustShake(TEXT("DustShake"));

	// Épaisseur de la boîte d'apparition et marge du masque au-dessus / au-dessous (comme ABlueDustVisual)
	static constexpr float BoxThickness = 2.f;
	static constexpr float MaskHeight = 300.f;

	// Longueur d'une vague de l'ondulation (cm) : environ une ondulation par case
	static constexpr float WobbleWavelength = 200.f;
}

AChaseDustWisp::AChaseDustWisp()
{
	// Acteur de courte vie qui bouge à chaque frame : Tick activé par Launch (ou par le fondu), jusqu'à sa destruction
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Effect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Effect"));
	RootComponent = Effect;
	Effect->SetAutoActivate(false);   // démarré par Launch, une fois les paramètres connus
	Effect->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // ne bloque jamais le clic sur les cases
}

void AChaseDustWisp::Launch(UNiagaraSystem* System, const UCreatureEntityType* Settings, const TArray<FVector>& Points,
	AActor* Creature, const FChaseDustWispMotion& InMotion)
{
	if (!System || !Settings || !Creature || !Effect || Points.Num() < 2)
	{
		Destroy();
		return;
	}

	CreatureActor = Creature;
	PathPoints = Points;
	TargetHeight = Settings->DetectionParticlesTargetHeight;   // même point visé que l'aspiration
	PathPoints.Last() = Creature->GetActorLocation() + FVector(0.f, 0.f, TargetHeight);
	UpdateLengths();

	Motion = InMotion;
	Motion.Acceleration = FMath::Max(Motion.Acceleration, 1.f);
	Motion.FlightTime = FMath::Max(Motion.FlightTime, 0.1f);
	Length = FMath::Max(Settings->ChasePlayerDustLength, 1.f);
	Width = FMath::Max(InMotion.Width > 0.f ? InMotion.Width : Settings->ChasePlayerDustWidth, 1.f);
	FadeTime = FMath::Max(Settings->ChasePlayerDustFadeTime, 0.05f);
	Wobble = FMath::RandRange(-1.f, 1.f) * Settings->ChasePlayerDustWobble;
	WobblePhase = FMath::RandRange(0.f, 2.f * PI);

	Effect->SetAsset(System);
	Effect->SetVariableFloat(ChaseDustWisp::DustDensity, Motion.Density);
	Effect->SetVariableFloat(ChaseDustWisp::DustSize, Motion.Size);
	Effect->SetVariableFloat(ChaseDustWisp::DustShake, Settings->ChasePlayerDustShake);
	PushParameters(PathPoints[0], PathPoints[0]);   // longueur nulle au départ : la traînée sort de son point de départ
	Effect->Activate(true);
	SetActorTickEnabled(true);
}

void AChaseDustWisp::Dissipate()
{
	StartFade();
}

void AChaseDustWisp::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bFading)
	{
		FadeElapsed += DeltaSeconds;
		Alpha = 1.f - FMath::Clamp(FadeElapsed / FadeTime, 0.f, 1.f);
		PushParameters(LastTail, LastHead);
		if (Alpha <= 0.f)
		{
			Destroy();
		}
		return;
	}

	// La tête de la Créature bouge pendant ses pas : le bout du chemin la suit
	if (const AActor* Creature = CreatureActor.Get())
	{
		PathPoints.Last() = Creature->GetActorLocation() + FVector(0.f, 0.f, TargetHeight);
		UpdateLengths();
	}

	// Distance à parcourir : jusqu'à la tête, ou MaxDistance si plus court (la traînée s'efface en route)
	const float Travel = Motion.MaxDistance > 0.f ? FMath::Min(Motion.MaxDistance, TotalLength) : TotalLength;
	// Vitesse constante : durée déduite de la distance (recalculée, la tête bouge)
	const float FlightTime = Motion.Speed > 0.f ? FMath::Max(Travel / Motion.Speed, 0.1f) : Motion.FlightTime;

	// Avancée en t^Acceleration : 1 = vitesse constante, plus = lente au départ, rapide en arrivant (aspiration).
	// Après t = 1, elle continue à la vitesse atteinte (dérivée de t^p en 1 = p) pour que la queue rejoigne l'avant
	Elapsed += DeltaSeconds;
	const float T = Elapsed / FlightTime;
	const float P = Motion.Acceleration;
	const float HeadDistance = (T <= 1.f ? FMath::Pow(T, P) : 1.f + P * (T - 1.f)) * Travel;
	const float TailDistance = HeadDistance - Length;

	const FVector Head = GetPathPoint(FMath::Min(HeadDistance, Travel));
	PushParameters(GetPathPoint(FMath::Clamp(TailDistance, 0.f, Travel)), Head);

	// Queue arrivée au bout à son tour (avalée par la tête, ou fin de MaxDistance) : fondu puis destruction
	if (TailDistance >= Travel)
	{
		StartFade();
	}
}

void AChaseDustWisp::UpdateLengths()
{
	CumulativeLengths.SetNum(PathPoints.Num());
	CumulativeLengths[0] = 0.f;
	for (int32 Index = 1; Index < PathPoints.Num(); ++Index)
	{
		CumulativeLengths[Index] = CumulativeLengths[Index - 1] + FVector::Dist(PathPoints[Index - 1], PathPoints[Index]);
	}
	TotalLength = FMath::Max(CumulativeLengths.Last(), 1.f);
}

FVector AChaseDustWisp::GetPathPoint(float D) const
{
	// Segment du chemin qui contient la distance D, puis position sur ce segment
	int32 Segment = 1;
	while (Segment < PathPoints.Num() - 1 && CumulativeLengths[Segment] < D)
	{
		++Segment;
	}
	const FVector& A = PathPoints[Segment - 1];
	const FVector& B = PathPoints[Segment];
	const float SegmentLength = FMath::Max(CumulativeLengths[Segment] - CumulativeLengths[Segment - 1], KINDA_SMALL_NUMBER);
	const float Alpha01 = FMath::Clamp((D - CumulativeLengths[Segment - 1]) / SegmentLength, 0.f, 1.f);
	const FVector OnPath = FMath::Lerp(A, B, Alpha01);

	// Ondulation sur le côté du lien, nulle au départ et à l'arrivée (la traînée sort du point et entre dans la tête)
	const FVector Side = FVector::CrossProduct(B - A, FVector::UpVector).GetSafeNormal();
	const float Taper = FMath::Sin(PI * FMath::Clamp(D / TotalLength, 0.f, 1.f));
	const float Wave = FMath::Sin(WobblePhase + D * 2.f * PI / ChaseDustWisp::WobbleWavelength);
	return OnPath + Side * Wobble * Taper * Wave;
}

void AChaseDustWisp::PushParameters(const FVector& Tail, const FVector& Head)
{
	if (!Effect)
	{
		return;
	}
	LastTail = Tail;
	LastHead = Head;

	Effect->SetVariablePosition(ChaseDustWisp::SegmentStart, Tail);
	Effect->SetVariablePosition(ChaseDustWisp::SegmentEnd, Head);

	// Même principe que ABlueDustVisual : le système au centre du segment, une boîte alignée monde autour
	// (les liens sont orthogonaux : elle colle à la traînée, sauf brièvement dans les virages).
	// Les particules naissent dans la boîte (à l'avant) et meurent hors du masque (à l'arrière) : elles « filent ».
	SetActorLocation((Tail + Head) * 0.5f);
	const FVector Delta = Head - Tail;
	const FVector Footprint(FMath::Abs(Delta.X) + Width, FMath::Abs(Delta.Y) + Width, FMath::Abs(Delta.Z));
	Effect->SetVariableVec3(ChaseDustWisp::SegmentBoxSize,
		FVector(Footprint.X, Footprint.Y, Footprint.Z + ChaseDustWisp::BoxThickness));
	Effect->SetVariableVec3(ChaseDustWisp::SegmentMaskSize,
		FVector(Footprint.X, Footprint.Y, Footprint.Z + 2.f * ChaseDustWisp::MaskHeight));
	Effect->SetVariableFloat(ChaseDustWisp::SegmentLength, Delta.Size());
	Effect->SetVariableFloat(ChaseDustWisp::TrailAlpha, Alpha);
}

void AChaseDustWisp::StartFade()
{
	if (bFading)
	{
		return;
	}
	bFading = true;
	FadeElapsed = 0.f;
	if (Effect)
	{
		Effect->Deactivate();   // plus de nouvelles particules ; celles en vie s'effacent avec TrailAlpha
	}
	SetActorTickEnabled(true);   // Dissipate peut arriver avant Launch : le fondu a besoin du Tick
}
