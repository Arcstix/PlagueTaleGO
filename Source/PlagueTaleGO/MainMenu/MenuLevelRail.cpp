#include "MenuLevelRail.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SplineComponent.h"

namespace
{
	constexpr float SnapTolerance = 0.5f;
}

AMenuLevelRail::AMenuLevelRail()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	Spline->SetupAttachment(Root);
	Spline->ClearSplinePoints(false);
	Spline->AddSplinePoint(FVector::ZeroVector, ESplineCoordinateSpace::Local, false);
	Spline->AddSplinePoint(FVector(3000.f, 0.f, 0.f), ESplineCoordinateSpace::Local, true);

	CameraMount = CreateDefaultSubobject<USceneComponent>(TEXT("CameraMount"));
	CameraMount->SetupAttachment(Root);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraMount);
	Camera->SetRelativeLocationAndRotation(FVector(-1200.f, 0.f, 1800.f), FRotator(-55.f, 0.f, 0.f));
}

void AMenuLevelRail::BeginPlay()
{
	Super::BeginPlay();
	MaxDistance = Spline->GetSplineLength();
	MoveTo(PreviewDistance, true);
}

void AMenuLevelRail::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyDistance(FMath::Clamp(PreviewDistance, 0.f, Spline->GetSplineLength()));
}

void AMenuLevelRail::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	CurrentDistance = SnapSpeed > 0.f ? FMath::FInterpTo(CurrentDistance, TargetDistance, DeltaTime, SnapSpeed) : TargetDistance;
	if (FMath::IsNearlyEqual(CurrentDistance, TargetDistance, SnapTolerance))
	{
		CurrentDistance = TargetDistance;
		SetActorTickEnabled(false);
	}
	ApplyDistance(CurrentDistance);
}

float AMenuLevelRail::GetDistanceOfLocation(const FVector& WorldLocation) const
{
	const float InputKey = Spline->FindInputKeyClosestToWorldLocation(WorldLocation);
	return Spline->GetDistanceAlongSplineAtSplineInputKey(InputKey);
}

void AMenuLevelRail::MoveTo(float Distance, bool bInstant)
{
	TargetDistance = FMath::Clamp(Distance, MinDistance, MaxDistance);
	if (bInstant)
	{
		CurrentDistance = TargetDistance;
		SetActorTickEnabled(false);
		ApplyDistance(CurrentDistance);
		return;
	}
	SetActorTickEnabled(true);
}

void AMenuLevelRail::DragBy(float ScreenDelta)
{
	CurrentDistance = FMath::Clamp(CurrentDistance + ScreenDelta * DragSpeed * (bInvertDrag ? -1.f : 1.f), MinDistance - Overscroll, MaxDistance + Overscroll);
	TargetDistance = CurrentDistance;
	SetActorTickEnabled(false);
	ApplyDistance(CurrentDistance);
}

void AMenuLevelRail::SetBounds(float InMinDistance, float InMaxDistance)
{
	const float SplineLength = Spline->GetSplineLength();
	MinDistance = FMath::Clamp(FMath::Min(InMinDistance, InMaxDistance), 0.f, SplineLength);
	MaxDistance = FMath::Clamp(FMath::Max(InMinDistance, InMaxDistance), 0.f, SplineLength);
}

void AMenuLevelRail::ApplyDistance(float Distance)
{
	// Hors des bornes de la spline (overscroll), on prolonge le long de la tangente de l'extrémité
	const float SplineLength = Spline->GetSplineLength();
	const float ClampedDistance = FMath::Clamp(Distance, 0.f, SplineLength);
	const FVector Direction = Spline->GetDirectionAtDistanceAlongSpline(ClampedDistance, ESplineCoordinateSpace::World);
	const FVector Location = Spline->GetLocationAtDistanceAlongSpline(ClampedDistance, ESplineCoordinateSpace::World)
		+ Direction * (Distance - ClampedDistance);
	CameraMount->SetWorldLocation(Location);
}
