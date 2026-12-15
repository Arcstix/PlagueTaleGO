#include "BlueDustVisual.h"

#include "Components/SceneComponent.h"
#include "NiagaraComponent.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Board/BoardNode.h"
#include "PlagueTaleGO/Entities/ABoardPawn.h"

ABlueDustVisual::ABlueDustVisual()
{
	// Tick seulement pendant une animation (construction, déconstruction, fondu)
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Effect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Effect"));
	Effect->SetupAttachment(Root);
	// Démarré par BeginSegment : l'effet ne doit pas partir tout seul au spawn (ni dans l'aperçu du BP)
	Effect->SetAutoActivate(false);
	// Un effet n'intercepte jamais le clic destiné à la case en dessous
	Effect->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

// ---------------------------------------------------------------------------
// Pilotage
// ---------------------------------------------------------------------------
void ABlueDustVisual::BeginSegment(const FBlueDustTrace& Trace, ABoardPawn* InOwner)
{
	if (!Trace.Node)
	{
		Destroy();
		return;
	}

	// Posée SUR les cases (demande GP, 11/12/2026) : TrailHeight compte depuis le dessus du mesh des cases,
	// pas depuis leur origine (sinon la trace passe dans le mesh). Même hauteur aux deux bouts : le segment
	// reste horizontal (la boîte d'apparition est fine en Z), à la hauteur de la plus haute des deux cases
	float SurfaceZ = Trace.Node->GetSurfaceZ();
	if (Trace.ExitNode)
	{
		SurfaceZ = FMath::Max(SurfaceZ, Trace.ExitNode->GetSurfaceZ());
	}
	const float TrailZ = SurfaceZ + TrailHeight;

	StartAnchor = Trace.Node->GetActorLocation();
	StartAnchor.Z = TrailZ;
	ExitAnchor = Trace.ExitNode ? Trace.ExitNode->GetActorLocation() : StartAnchor;
	ExitAnchor.Z = TrailZ;

	// Longueur nulle au départ : la fin va suivre le propriétaire
	CurrentStart = StartAnchor;
	CurrentEnd = StartAnchor;
	Alpha = 1.f;
	OwnerPawn = InOwner;
	Phase = EPhase::Growing;
	PhaseElapsed = 0.f;

	if (Effect)
	{
		Effect->Activate(true);
	}
	PushDensity();   // trace neuve : pleine densité jusqu'à ce que le composant envoie son âge
	PushParameters();
	SetActorTickEnabled(true);

	K2_OnTraceShown();
}

void ABlueDustVisual::Retract(EBlueDustRemovalReason Reason, bool bFromExit, float Duration)
{
	if (Phase == EPhase::RetractingStart || Phase == EPhase::RetractingEnd || Phase == EPhase::FadingOut)
	{
		return;
	}

	K2_OnTraceHidden(Reason);

	Phase = bFromExit ? EPhase::RetractingEnd : EPhase::RetractingStart;
	RetractStartFrom = CurrentStart;
	PhaseElapsed = 0.f;
	PhaseDuration = FMath::Max(Duration, 0.f);
	SetActorTickEnabled(true);
}

void ABlueDustVisual::FadeOut(EBlueDustRemovalReason Reason)
{
	if (Phase == EPhase::FadingOut)
	{
		return;
	}

	K2_OnTraceHidden(Reason);
	StartFadeOut();
}

void ABlueDustVisual::SetLifetimeRatio(float Ratio)
{
	LifetimeRatio = FMath::Clamp(Ratio, 0.f, 1.f);
	if (Effect && !LifetimeRatioParameter.IsNone())
	{
		Effect->SetVariableFloat(LifetimeRatioParameter, LifetimeRatio);
	}
}

void ABlueDustVisual::SetProximityRatio(float Ratio)
{
	ProximityRatio = FMath::Clamp(Ratio, 0.f, 1.f);
	PushDensity();
}

void ABlueDustVisual::PushDensity()
{
	if (!Effect)
	{
		return;
	}
	// ProximityRatio = 1 juste derrière le joueur (N-1), 0 pour la plus ancienne. Densité = de OldestDensity
	// (vieille trace) à 1 (trace neuve). Les particules déjà émises ne changent pas : la nouvelle densité
	// s'installe en une vie de particule
	// Même courbe pour la taille : plus loin du joueur = moins de particules ET plus petites
	const float Curve = FMath::Pow(ProximityRatio, DensityFalloff);
	const float Density = FMath::Lerp(OldestDensity, 1.f, Curve);
	const float Size = FMath::Lerp(OldestSize, 1.f, Curve);
	// DEBUG (densité de la poussière) : à repasser en Verbose une fois la feature validée
	UE_LOG(LogPlagueTaleGO, Log, TEXT("[BlueDust] %s : densité %.2f, taille %.2f (proximité %.2f)."), *GetName(), Density, Size, ProximityRatio);
	if (!DensityParameter.IsNone())
	{
		Effect->SetVariableFloat(DensityParameter, Density);
	}
	if (!SizeParameter.IsNone())
	{
		Effect->SetVariableFloat(SizeParameter, Size);
	}
}

void ABlueDustVisual::SetShake(float Amplitude, float BlendTime)
{
	Amplitude = FMath::Max(Amplitude, 0.f);
	if (FMath::IsNearlyEqual(Amplitude, ShakeTarget))
	{
		return;
	}
	ShakeFrom = ShakeCurrent;
	ShakeTarget = Amplitude;
	ShakeBlendDuration = FMath::Max(BlendTime, 0.f);
	ShakeBlendElapsed = 0.f;
	bShakeBlending = true;
	SetActorTickEnabled(true);   // au moins un Tick pour envoyer la nouvelle valeur au Niagara
}

void ABlueDustVisual::SetDim(float Amount, float BlendTime)
{
	Amount = FMath::Clamp(Amount, 0.f, 1.f);
	if (FMath::IsNearlyEqual(Amount, DimTarget))
	{
		return;
	}
	DimFrom = DimCurrent;
	DimTarget = Amount;
	DimBlendDuration = FMath::Max(BlendTime, 0.f);
	DimBlendElapsed = 0.f;
	bDimBlending = true;
	SetActorTickEnabled(true);   // le Tick fait la transition, puis se coupe seul
}

// ---------------------------------------------------------------------------
// Animation
// ---------------------------------------------------------------------------
void ABlueDustVisual::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	PhaseElapsed += DeltaSeconds;
	const ABoardPawn* OwnerEntity = OwnerPawn.Get();
	const bool bOwnerMoving = OwnerEntity && OwnerEntity->IsMoving();

	switch (Phase)
	{
	case EPhase::Growing:
		if (bOwnerMoving)
		{
			CurrentEnd = GetOwnerPointOnSegment();
		}
		else
		{
			// Le propriétaire est arrivé : le segment est complet
			CurrentEnd = ExitAnchor;
			Phase = EPhase::Idle;
		}
		break;

	case EPhase::RetractingStart:
	{
		const float Progress = PhaseDuration > KINDA_SMALL_NUMBER ? FMath::Clamp(PhaseElapsed / PhaseDuration, 0.f, 1.f) : 1.f;
		CurrentStart = FMath::Lerp(RetractStartFrom, CurrentEnd, Progress);
		if (Progress >= 1.f)
		{
			StartFadeOut();
		}
		break;
	}

	case EPhase::RetractingEnd:
		if (bOwnerMoving)
		{
			// Le propriétaire revient vers le début : la fin le suit, sans jamais dépasser le début
			CurrentEnd = GetOwnerPointOnSegment();
		}
		else
		{
			CurrentEnd = CurrentStart;
			StartFadeOut();
		}
		break;

	case EPhase::FadingOut:
		Alpha = 1.f - FMath::Clamp(PhaseElapsed / FMath::Max(FadeDuration, KINDA_SMALL_NUMBER), 0.f, 1.f);
		if (Alpha <= 0.f)
		{
			Destroy();
			return;
		}
		break;

	default:
		break;
	}

	if (bShakeBlending)
	{
		ShakeBlendElapsed += DeltaSeconds;
		const float BlendAlpha = ShakeBlendDuration > KINDA_SMALL_NUMBER ? FMath::Clamp(ShakeBlendElapsed / ShakeBlendDuration, 0.f, 1.f) : 1.f;
		ShakeCurrent = FMath::Lerp(ShakeFrom, ShakeTarget, BlendAlpha);
		if (BlendAlpha >= 1.f)
		{
			ShakeCurrent = ShakeTarget;
			bShakeBlending = false;
		}
	}

	if (bDimBlending)
	{
		DimBlendElapsed += DeltaSeconds;
		const float BlendAlpha = DimBlendDuration > KINDA_SMALL_NUMBER ? FMath::Clamp(DimBlendElapsed / DimBlendDuration, 0.f, 1.f) : 1.f;
		DimCurrent = FMath::Lerp(DimFrom, DimTarget, BlendAlpha);
		if (BlendAlpha >= 1.f)
		{
			DimCurrent = DimTarget;
			bDimBlending = false;
		}
	}

	PushParameters();   // envoie aussi l'amplitude du tremblement et le pâlissement

	// Segment complet et transitions finies : le Niagara garde la dernière valeur envoyée, plus besoin du Tick
	if ((Phase == EPhase::Idle || Phase == EPhase::Inactive) && !bShakeBlending && !bDimBlending)
	{
		SetActorTickEnabled(false);
	}
}

FVector ABlueDustVisual::GetOwnerPointOnSegment() const
{
	const ABoardPawn* OwnerEntity = OwnerPawn.Get();
	const FVector Segment = ExitAnchor - StartAnchor;
	const float LengthSquared = Segment.SizeSquared();
	if (!OwnerEntity || LengthSquared < KINDA_SMALL_NUMBER)
	{
		return StartAnchor;
	}

	// Projection de la position du propriétaire sur le segment, bornée à ses extrémités
	const float T = FMath::Clamp(FVector::DotProduct(OwnerEntity->GetActorLocation() - StartAnchor, Segment) / LengthSquared, 0.f, 1.f);
	return StartAnchor + Segment * T;
}

void ABlueDustVisual::StartFadeOut()
{
	Phase = EPhase::FadingOut;
	PhaseElapsed = 0.f;

	// Plus de nouvelles particules ; celles qui restent s'effacent avec TrailAlpha
	if (Effect)
	{
		Effect->Deactivate();
	}
	SetActorTickEnabled(true);
}

void ABlueDustVisual::PushParameters()
{
	if (!Effect)
	{
		return;
	}

	// SetVariable* vise les paramètres User du Niagara : le nom s'écrit sans le préfixe « User. ».
	// Un paramètre absent du Niagara est simplement ignoré.
	if (!SegmentStartParameter.IsNone())
	{
		Effect->SetVariablePosition(SegmentStartParameter, CurrentStart);
	}
	if (!SegmentEndParameter.IsNone())
	{
		Effect->SetVariablePosition(SegmentEndParameter, CurrentEnd);
	}

	// Le système se place au centre du segment : une zone d'apparition centrée sur lui suit le segment.
	// Émetteurs en espace monde : les particules déjà émises ne bougent pas avec lui.
	Effect->SetWorldLocation((CurrentStart + CurrentEnd) * 0.5f);

	// Boîte alignée sur les axes monde autour du segment. Les liens sont orthogonaux : elle colle au segment.
	// Elle déborde de BoxWidth / 2 à chaque extrémité, ce qui remplit les virages.
	const FVector Delta = CurrentEnd - CurrentStart;
	const FVector Footprint(FMath::Abs(Delta.X) + BoxWidth, FMath::Abs(Delta.Y) + BoxWidth, 0.f);
	if (!BoxSizeParameter.IsNone())
	{
		Effect->SetVariableVec3(BoxSizeParameter, FVector(Footprint.X, Footprint.Y, BoxThickness));
	}
	if (!MaskSizeParameter.IsNone())
	{
		// Boîte centrée sur le système (hauteur de la traînée) : 2 × MaskHeight pour couvrir MaskHeight au-dessus
		Effect->SetVariableVec3(MaskSizeParameter, FVector(Footprint.X, Footprint.Y, 2.f * MaskHeight));
	}
	if (!SegmentLengthParameter.IsNone())
	{
		Effect->SetVariableFloat(SegmentLengthParameter, Delta.Size());
	}
	if (!AlphaParameter.IsNone())
	{
		Effect->SetVariableFloat(AlphaParameter, Alpha * (1.f - DimCurrent));   // pâlie pendant une aspiration
	}
	if (!ShakeParameter.IsNone())
	{
		Effect->SetVariableFloat(ShakeParameter, ShakeCurrent);
	}
}
