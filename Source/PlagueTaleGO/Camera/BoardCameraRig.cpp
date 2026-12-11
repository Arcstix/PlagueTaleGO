// Fill out your copyright notice in the Description page of Project Settings.


#include "BoardCameraRig.h"

#include "BoardCameraBehavior.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/SpringArmComponent.h"

namespace
{
	// En dessous de ces écarts, la cible est considérée comme atteinte
	constexpr float PivotTolerance = 0.5f;       // cm
	constexpr float AngleTolerance = 0.05f;      // degrés
	constexpr float ArmLengthTolerance = 0.5f;   // cm
}

// Sets default values
ABoardCameraRig::ABoardCameraRig()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;   // tick seulement pendant un mouvement

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(Root);
	SpringArm->bDoCollisionTest = false;          // le décor ne rapproche jamais la caméra
	SpringArm->bUsePawnControlRotation = false;
	SpringArm->bEnableCameraLag = false;          // le lissage est fait par le rig
	SpringArm->bEnableCameraRotationLag = false;
	SpringArm->SetUsingAbsoluteRotation(true);    // l'orientation ne dépend que de la pose

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);

	// Trouvé par ABoardPlayerController::SetupBoardCamera
	Tags.Add(TEXT("BoardCamera"));
}

// Called when the game starts or when spawned
void ABoardCameraRig::BeginPlay()
{
	Super::BeginPlay();
	// Le bras se met à jour après le rig dans la même image : pas d'image de retard
	SpringArm->PrimaryComponentTick.AddPrerequisite(this, PrimaryActorTick);

	// Valeurs réglées dans le BP / le niveau, restaurées après chaque secousse
	BaseFieldOfView = Camera->FieldOfView;
	BaseCameraLocation = Camera->GetRelativeLocation();

	SetTargetPose(GetFramingPose(), true);

	if (Behavior)
	{
		Behavior->Activate(this);
	}
}

void ABoardCameraRig::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Behavior)
	{
		Behavior->Deactivate();
	}
	Super::EndPlay(EndPlayReason);
}

void ABoardCameraRig::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Aperçu dans l'éditeur : la caméra est déjà à sa pose de départ
	ApplyArm(GetFramingPose());
}

FBoardCameraPose ABoardCameraRig::GetFramingPose() const
{
	FBoardCameraPose Pose;
	Pose.Pivot = GetActorLocation();
	Pose.Pitch = StartPitch;
	Pose.Yaw = StartYaw;
	Pose.ArmLength = StartArmLength;
	return Pose;
}

void ABoardCameraRig::ApplyPose(const FBoardCameraPose& Pose)
{
	SetActorLocation(Pose.Pivot);
	ApplyArm(Pose);
}

void ABoardCameraRig::ApplyArm(const FBoardCameraPose& Pose)
{
	SpringArm->SetWorldRotation(Pose.GetRotation());
	SpringArm->TargetArmLength = Pose.ArmLength;
}

bool ABoardCameraRig::HasReachedTarget() const
{
	return FVector::Dist(CurrentPose.Pivot, TargetPose.Pivot) <= PivotTolerance
		&& FMath::Abs(FRotator::NormalizeAxis(CurrentPose.Pitch - TargetPose.Pitch)) <= AngleTolerance
		&& FMath::Abs(FRotator::NormalizeAxis(CurrentPose.Yaw - TargetPose.Yaw)) <= AngleTolerance
		&& FMath::Abs(CurrentPose.ArmLength - TargetPose.ArmLength) <= ArmLengthTolerance;
}

// Called every frame
void ABoardCameraRig::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bPoseMoving)
	{
		CurrentPose.Pivot = FMath::VInterpTo(CurrentPose.Pivot, TargetPose.Pivot, DeltaTime, PivotSpeed);

		// RInterpTo prend le chemin le plus court : de 350° à 10°, la caméra passe par 0°
		const FRotator NewRotation = FMath::RInterpTo(CurrentPose.GetRotation(), TargetPose.GetRotation(), DeltaTime, RotationSpeed);
		CurrentPose.Pitch = NewRotation.Pitch;
		CurrentPose.Yaw = NewRotation.Yaw;

		CurrentPose.ArmLength = FMath::FInterpTo(CurrentPose.ArmLength, TargetPose.ArmLength, DeltaTime, ArmLengthSpeed);

		if (HasReachedTarget())
		{
			CurrentPose = TargetPose;     // on termine pile sur la cible
			bPoseMoving = false;
		}

		ApplyPose(CurrentPose);
	}

	UpdateImpact(DeltaTime);
	RefreshTickEnabled();
}

void ABoardCameraRig::SetTargetPose(const FBoardCameraPose& NewTarget, bool bInstant)
{
	TargetPose = NewTarget;

	if (bInstant)
	{
		CurrentPose = TargetPose;
		ApplyPose(CurrentPose);
		bPoseMoving = false;
	}
	else
	{
		bPoseMoving = !HasReachedTarget();
	}
	RefreshTickEnabled();
}

void ABoardCameraRig::RefreshTickEnabled()
{
	SetActorTickEnabled(bPoseMoving || bImpactActive);
}

void ABoardCameraRig::StartImpact(UObject* Source, const FBoardCameraImpact& Impact)
{
	if (!Source)
	{
		return;
	}
	ImpactSources.AddUnique(Source);
	ActiveImpact = Impact;
	if (!bImpactActive)
	{
		// Nouvel effet. Sinon : il continue, et zoom / amplitude glissent vers les nouvelles valeurs (UpdateImpact)
		ImpactDelayLeft = FMath::Max(Impact.Delay, 0.f);
		ImpactSeed = FMath::FRandRange(0.f, 1000.f);   // un tremblement différent à chaque fois
		ImpactTime = 0.f;
		CurrentImpactZoom = Impact.ZoomFOV;
		CurrentImpactShake = Impact.ShakeAmplitude;
		bImpactActive = true;
	}
	RefreshTickEnabled();
}

void ABoardCameraRig::StopImpact(UObject* Source)
{
	ImpactSources.Remove(Source);
	// Le retour à la normale se fait dans UpdateImpact (plus aucune source valide)
}

void ABoardCameraRig::UpdateImpact(float DeltaTime)
{
	if (!bImpactActive)
	{
		return;
	}

	ImpactSources.RemoveAll([](const TWeakObjectPtr<UObject>& Source) { return !Source.IsValid(); });
	const bool bRequested = ImpactSources.Num() > 0;

	if (bRequested && ImpactDelayLeft > 0.f)
	{
		ImpactDelayLeft -= DeltaTime;   // encore dans le Delay
		return;
	}

	// Poids : monte vers 1 en BlendInTime tant que c'est demandé, redescend vers 0 en BlendOutTime sinon
	const float BlendTime = bRequested ? ActiveImpact.BlendInTime : ActiveImpact.BlendOutTime;
	const float Step = BlendTime > KINDA_SMALL_NUMBER ? DeltaTime / BlendTime : 1.f;
	ImpactWeight = FMath::Clamp(ImpactWeight + (bRequested ? Step : -Step), 0.f, 1.f);

	if (!bRequested && ImpactWeight <= 0.f)
	{
		// Fin : la caméra revient exactement à son état hors effet
		bImpactActive = false;
		Camera->SetRelativeLocation(BaseCameraLocation);
		Camera->SetFieldOfView(BaseFieldOfView);
		return;
	}

	// Courbe douce du poids (départ et arrivée sans à-coup)
	const float Eased = FMath::InterpEaseInOut(0.f, 1.f, ImpactWeight, 2.f);

	// Réglages changés en cours d'effet (ex. fin de l'aspiration : zoom réduit) : transition douce, pas de saut
	CurrentImpactZoom = FMath::FInterpTo(CurrentImpactZoom, ActiveImpact.ZoomFOV, DeltaTime, ImpactSettingsBlendSpeed);
	CurrentImpactShake = FMath::FInterpTo(CurrentImpactShake, ActiveImpact.ShakeAmplitude, DeltaTime, ImpactSettingsBlendSpeed);

	// Tremblement : bruit de Perlin (plus doux qu'un aléatoire pur) sur les axes droite / haut de la caméra.
	// La caméra est attachée au bout du bras : son repère relatif suit son orientation
	ImpactTime += DeltaTime;
	const float NoiseTime = ImpactTime * ActiveImpact.ShakeFrequency;
	const FVector Offset(0.f,
		FMath::PerlinNoise1D(ImpactSeed + NoiseTime),
		FMath::PerlinNoise1D(ImpactSeed + 500.f + NoiseTime));   // valeurs continues entre -1 et 1
	Camera->SetRelativeLocation(BaseCameraLocation + Offset * CurrentImpactShake * Eased);

	// Zoom : champ de vision réduit tant que l'effet dure
	Camera->SetFieldOfView(BaseFieldOfView - CurrentImpactZoom * Eased);
}

void ABoardCameraRig::HandleViewStep(int32 Step)
{
	if (Behavior)
	{
		Behavior->HandleViewStep(Step);
	}
}

void ABoardCameraRig::HandleDragStart()
{
	if (Behavior)
	{
		Behavior->HandleDragStart();
	}
}

void ABoardCameraRig::HandleDrag(const FVector2D& MouseDelta)
{
	if (Behavior)
	{
		Behavior->HandleDrag(MouseDelta);
	}
}

void ABoardCameraRig::HandleDragEnd()
{
	if (Behavior)
	{
		Behavior->HandleDragEnd();
	}
}

void ABoardCameraRig::HandlePlayerArrived(ABoardNode* Node)
{
	if (Behavior)
	{
		Behavior->HandlePlayerArrived(Node);
	}
}

